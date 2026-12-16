#include "settings.h"
#include <Preferences.h>

static const uint32_t MAGIC = 0x5A460004;
static Preferences prefs;

void settingsDefaults(Config& c) {
  memset(&c, 0, sizeof(c));
  c.magic = MAGIC;
  for (int k = 0; k < NUM_V; k++) c.v[k] = {true, DEFAULT_UV, DEFAULT_OV, 1.0f};
  for (int k = 0; k < NUM_I; k++) c.i[k] = {true, DEFAULT_OC, 1.0f, 0.0f};
  for (int k = 0; k < NUM_T; k++) c.t[k] = {true, DEFAULT_TEMP_HI, 0.0f};
  for (int k = 0; k < NUM_DOOR; k++) c.d[k] = {true, DEFAULT_MAG_MV};
  c.irThr = DEFAULT_IR_MV;
  for (int k = 0; k < NUM_V; k++) c.wlim[k] = 0.0f;
}

void settingsLoad(Config& c) {
  settingsDefaults(c);
  prefs.begin("safeguard", false);   // read-write creates the namespace on first boot
  if (prefs.getBytesLength("cfg") == sizeof(Config)) {
    Config t;
    prefs.getBytes("cfg", &t, sizeof(t));
    if (t.magic == MAGIC) c = t;
  }
  prefs.end();
}

void settingsSave(const Config& c) {
  prefs.begin("safeguard", false);
  prefs.putBytes("cfg", &c, sizeof(c));
  prefs.end();
}
