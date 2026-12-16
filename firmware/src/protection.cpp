#include "protection.h"
#include "sensors.h"
#include <math.h>

static SemaphoreHandle_t gLock;
static Config   gCfg;
static Snapshot gSnap;
static int      gHallBase[NUM_DOOR];
static int      gVmv[NUM_V], gImv[NUM_I], gTmv[NUM_T];   // last raw pin readings (for calibration)
static bool     gHaveSample = false;
static volatile bool gRecal = false;

struct Button { uint8_t pin; bool state; uint32_t t; };
static Button bEmg = {PIN_BTN_EMERGENCY, false, 0};
static Button bRst = {PIN_BTN_RESET,     false, 0};
static Button bLck = {PIN_BTN_LOCKDOWN,  false, 0};

static bool buttonPressed(Button& b) {
  bool now = (digitalRead(b.pin) == LOW);
  if (now != b.state && millis() - b.t > DEBOUNCE_MS) {
    b.state = now;
    b.t = millis();
    return now;
  }
  return false;
}

// ---- conversions (uncalibrated; gain / offset from the web page are applied afterwards) ----
static float uncalVolt(int mv) { return mv / 1000.0f * VOLT_DIVIDER; }
static float uncalAmp(int mv)  { return mv / 1000.0f / (SHUNT_OHMS * CURR_AMP_GAIN); }

static bool ntcCelsius(int mv, float& tc) {
  if (mv < NTC_MV_MIN || mv > NTC_MV_MAX) return false;
  float v = (float)mv;
  float r = NTC_PULLUP * v / (NTC_VCC_MV - v);
  float inv = 1.0f / NTC_T0_K + logf(r / NTC_R0) / NTC_BETA;
  tc = 1.0f / inv - 273.15f;
  return true;
}

// ---- statistics ----
static void track(Stat& s, float x) {
  if (!s.has) { s.mn = s.mx = x; s.has = true; }
  else { if (x < s.mn) s.mn = x; if (x > s.mx) s.mx = x; }
}
static void feed(Stat& s, float x) {            // smooth + track
  if (!s.seen) { s.cur = x; s.seen = true; }
  else s.cur += SMOOTH_ALPHA * (x - s.cur);
  track(s, s.cur);
}

static void clearLocked() {
  for (int k = 0; k < NUM_V; k++) gSnap.vFault[k] = 0;
  for (int k = 0; k < NUM_I; k++) gSnap.ocFault[k] = false;
  for (int k = 0; k < NUM_T; k++) gSnap.tFault[k] = false;
  for (int k = 0; k < NUM_DOOR; k++) gSnap.magFault[k] = false;
  for (int k = 0; k < NUM_IR; k++) gSnap.fireLatched[k] = false;
  gSnap.emergency = EMG_NONE;
  gSnap.lockdown = false;
}

static void calibrateDoors() {
  long sum[NUM_DOOR] = {0};
  SensorReadings r;
  const int N = 10;
  for (int k = 0; k < N; k++) {
    sensorsRead(r);
    for (int i = 0; i < NUM_DOOR; i++) sum[i] += r.hallMv[i];
  }
  for (int i = 0; i < NUM_DOOR; i++) gHallBase[i] = (int)(sum[i] / N);
}

static void writeOutputs(const Snapshot& s) {
  bool fast = (millis() / 100) % 2;
  bool slow = (millis() / 500) % 2;
  bool override_ = s.emergency || s.lockdown;
  bool all = s.emergency ? fast : slow;

  for (int k = 0; k < NUM_V; k++) digitalWrite(PIN_LED_V[k], override_ ? all : (s.vFault[k] != 0));
  for (int k = 0; k < NUM_I; k++) digitalWrite(PIN_LED_I[k], override_ ? all : s.ocFault[k]);
  for (int k = 0; k < NUM_T; k++) digitalWrite(PIN_LED_T[k], override_ ? all : (s.tFault[k] || s.tSensor[k]));
  for (int k = 0; k < NUM_DOOR; k++) digitalWrite(PIN_LED_DOOR[k], override_ ? all : s.magFault[k]);
  if (PIN_RELAY >= 0) digitalWrite(PIN_RELAY, s.relayClosed);
}

static void protectionTask(void*) {
  sensorsBegin();
  vTaskDelay(pdMS_TO_TICKS(200));
  calibrateDoors();

  for (;;) {
    if (gRecal) { gRecal = false; calibrateDoors(); }

    SensorReadings r;
    sensorsRead(r);                       // ~20-30 ms
    bool pE = buttonPressed(bEmg);
    bool pR = buttonPressed(bRst);
    bool pL = buttonPressed(bLck);

    xSemaphoreTake(gLock, portMAX_DELAY);
    Snapshot& s = gSnap;
    const Config& c = gCfg;

    if (pE && !s.emergency) s.emergency = EMG_BUTTON;
    if (pL) s.lockdown = true;
    if (pR) clearLocked();

    for (int k = 0; k < NUM_V; k++) gVmv[k] = r.vMv[k];
    for (int k = 0; k < NUM_I; k++) gImv[k] = r.iMv[k];
    for (int k = 0; k < NUM_T; k++) gTmv[k] = r.tMv[k];
    gHaveSample = true;

    for (int k = 0; k < NUM_V; k++) {
      feed(s.volt[k], uncalVolt(r.vMv[k]) * c.v[k].gain);
      float v = s.volt[k].cur;
      if (c.v[k].en && !s.vFault[k]) {
        if (v < c.v[k].uv)      s.vFault[k] = 1;
        else if (v > c.v[k].ov) s.vFault[k] = 2;
      }
    }
    for (int k = 0; k < NUM_I; k++) {
      float a = uncalAmp(r.iMv[k]) * c.i[k].gain - c.i[k].offset;
      if (a < 0) a = 0;
      feed(s.curr[k], a);
      if (c.i[k].en && s.curr[k].cur > c.i[k].oc) s.ocFault[k] = true;
    }
    for (int k = 0; k < NUM_V; k++) {                 // wattage = V x I of the same channel
      s.watt[k].cur = s.volt[k].cur * s.curr[k].cur;
      s.watt[k].seen = true;
      track(s.watt[k], s.watt[k].cur);
    }
    for (int k = 0; k < NUM_T; k++) {
      float tc;
      bool ok = ntcCelsius(r.tMv[k], tc);
      s.tSensor[k] = c.t[k].en && !ok;
      if (ok) {
        feed(s.temp[k], tc + c.t[k].offset);
        if (c.t[k].en && s.temp[k].cur > c.t[k].hi) s.tFault[k] = true;
      }
    }

    for (int k = 0; k < NUM_DOOR; k++) {
      s.hallDelta[k] = r.hallMv[k] - gHallBase[k];
      s.doorOpen[k] = abs(s.hallDelta[k]) > c.d[k].trip;
      if (c.d[k].en && s.doorOpen[k]) s.magFault[k] = true;
    }

    for (int k = 0; k < NUM_IR; k++) {
      s.irMv[k] = r.irMv[k];
      s.fireLive[k] = r.irMv[k] > c.irThr;
      if (s.fireLive[k] && !s.fireLatched[k]) {
        s.fireLatched[k] = true;
        if (!s.emergency) s.emergency = EMG_FIRE;
      }
    }

    bool any = s.emergency || s.lockdown;
    for (int k = 0; k < NUM_V; k++) any |= s.vFault[k] != 0;
    for (int k = 0; k < NUM_I; k++) any |= s.ocFault[k];
    for (int k = 0; k < NUM_T; k++) any |= s.tFault[k] || s.tSensor[k];
    for (int k = 0; k < NUM_DOOR; k++) any |= s.magFault[k];
    s.anyFault = any;
    s.relayClosed = !any;
    s.uptime = millis() / 1000;

    writeOutputs(s);
    xSemaphoreGive(gLock);

    vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
  }
}

void protectionBegin() {
  gLock = xSemaphoreCreateMutex();
  settingsLoad(gCfg);
  memset(&gSnap, 0, sizeof(gSnap));

  for (int k = 0; k < NUM_V; k++) pinMode(PIN_LED_V[k], OUTPUT);
  for (int k = 0; k < NUM_I; k++) pinMode(PIN_LED_I[k], OUTPUT);
  for (int k = 0; k < NUM_T; k++) pinMode(PIN_LED_T[k], OUTPUT);
  for (int k = 0; k < NUM_DOOR; k++) pinMode(PIN_LED_DOOR[k], OUTPUT);
  pinMode(PIN_BTN_EMERGENCY, INPUT_PULLUP);
  pinMode(PIN_BTN_RESET, INPUT_PULLUP);
  pinMode(PIN_BTN_LOCKDOWN, INPUT_PULLUP);
  if (PIN_RELAY >= 0) { pinMode(PIN_RELAY, OUTPUT); digitalWrite(PIN_RELAY, LOW); }

  xTaskCreate(protectionTask, "protect", 6144, nullptr, 3, nullptr);
}

void protectionGetSnapshot(Snapshot& s) {
  xSemaphoreTake(gLock, portMAX_DELAY);
  s = gSnap;
  xSemaphoreGive(gLock);
}

void protectionGetConfig(Config& c) {
  xSemaphoreTake(gLock, portMAX_DELAY);
  c = gCfg;
  xSemaphoreGive(gLock);
}

bool protectionSetConfig(const Config& c) {
  xSemaphoreTake(gLock, portMAX_DELAY);
  bool ok = !gSnap.lockdown;
  if (ok) { gCfg = c; settingsSave(gCfg); }
  xSemaphoreGive(gLock);
  return ok;
}

bool protectionReset() {
  xSemaphoreTake(gLock, portMAX_DELAY);
  bool ok = !gSnap.lockdown;
  if (ok) clearLocked();
  xSemaphoreGive(gLock);
  return ok;
}

void protectionEmergency() {
  xSemaphoreTake(gLock, portMAX_DELAY);
  if (!gSnap.emergency) gSnap.emergency = EMG_WEB;
  xSemaphoreGive(gLock);
}

void protectionResetMinMax(int which, int ch) {
  xSemaphoreTake(gLock, portMAX_DELAY);
  for (int k = 0; k < NUM_V; k++) {
    if (ch >= 0 && ch != k) continue;
    if (which == MM_ALL || which == MM_VOLT) gSnap.volt[k].has = false;
    if (which == MM_ALL || which == MM_CURR) gSnap.curr[k].has = false;
    if (which == MM_ALL || which == MM_WATT) gSnap.watt[k].has = false;
  }
  for (int k = 0; k < NUM_T; k++) {
    if (ch >= 0 && ch != k) continue;
    if (which == MM_ALL || which == MM_TEMP) gSnap.temp[k].has = false;
  }
  xSemaphoreGive(gLock);
}

// ---------------------------------------------------------------- calibration
int protectionCalVolt(int ch, float actual) {
  if (ch < 0 || ch >= NUM_V || !(actual > 0.05f)) return OP_BAD;
  int rc = OP_BAD;
  xSemaphoreTake(gLock, portMAX_DELAY);
  if (gSnap.lockdown) rc = OP_LOCKED;
  else if (gHaveSample) {
    float u = uncalVolt(gVmv[ch]);
    if (u > 0.05f) {
      float g = actual / u;
      if (g > 0.5f && g < 2.0f) { gCfg.v[ch].gain = g; settingsSave(gCfg); rc = OP_OK; }
    }
  }
  xSemaphoreGive(gLock);
  return rc;
}

int protectionCalCurrZero(int ch) {
  if (ch < 0 || ch >= NUM_I) return OP_BAD;
  int rc = OP_BAD;
  xSemaphoreTake(gLock, portMAX_DELAY);
  if (gSnap.lockdown) rc = OP_LOCKED;
  else if (gHaveSample) {
    float off = uncalAmp(gImv[ch]) * gCfg.i[ch].gain;
    if (fabsf(off) < 1.0f) { gCfg.i[ch].offset = off; settingsSave(gCfg); rc = OP_OK; }
  }
  xSemaphoreGive(gLock);
  return rc;
}

int protectionCalCurrGain(int ch, float actual) {
  if (ch < 0 || ch >= NUM_I || !(actual > 0.05f)) return OP_BAD;
  int rc = OP_BAD;
  xSemaphoreTake(gLock, portMAX_DELAY);
  if (gSnap.lockdown) rc = OP_LOCKED;
  else if (gHaveSample) {
    float u = uncalAmp(gImv[ch]);
    if (u > 0.01f) {
      float g = (actual + gCfg.i[ch].offset) / u;
      if (g > 0.5f && g < 2.0f) { gCfg.i[ch].gain = g; settingsSave(gCfg); rc = OP_OK; }
    }
  }
  xSemaphoreGive(gLock);
  return rc;
}

int protectionCalTemp(int ch, float actual) {
  if (ch < 0 || ch >= NUM_T || actual < -40.0f || actual > 150.0f) return OP_BAD;
  int rc = OP_BAD;
  xSemaphoreTake(gLock, portMAX_DELAY);
  if (gSnap.lockdown) rc = OP_LOCKED;
  else if (gHaveSample) {
    float tc;
    if (ntcCelsius(gTmv[ch], tc) && fabsf(actual - tc) < 30.0f) {
      gCfg.t[ch].offset = actual - tc;
      settingsSave(gCfg);
      rc = OP_OK;
    }
  }
  xSemaphoreGive(gLock);
  return rc;
}

int protectionCalDoors() {
  xSemaphoreTake(gLock, portMAX_DELAY);
  bool locked = gSnap.lockdown;
  xSemaphoreGive(gLock);
  if (locked) return OP_LOCKED;
  gRecal = true;
  return OP_OK;
}
