#pragma once
#include "config.h"
#include "settings.h"

static_assert(NUM_V == NUM_I, "wattage pairs voltage k with current k");

enum { EMG_NONE = 0, EMG_BUTTON = 1, EMG_FIRE = 2, EMG_WEB = 3 };
enum { OP_OK = 0, OP_LOCKED = 1, OP_BAD = 2 };
enum { MM_ALL = 0, MM_VOLT = 1, MM_CURR = 2, MM_WATT = 3, MM_TEMP = 4 };

// live value + minimum / maximum seen since power-up (or since cleared)
struct Stat {
  float cur;
  float mn, mx;
  bool  seen;   // cur is valid
  bool  has;    // mn / mx are valid
};

struct Snapshot {
  // voltage
  Stat    volt[NUM_V];
  uint8_t vFault[NUM_V];        // latched: 0 ok, 1 under, 2 over
  // current
  Stat    curr[NUM_I];
  bool    ocFault[NUM_I];       // latched
  // wattage = voltage k x current k
  Stat    watt[NUM_V];
  // temperature
  Stat    temp[NUM_T];
  bool    tFault[NUM_T];        // latched over-temperature
  bool    tSensor[NUM_T];       // live: NTC open / shorted / out of range
  // doors
  int     hallDelta[NUM_DOOR];
  bool    doorOpen[NUM_DOOR];
  bool    magFault[NUM_DOOR];
  // fire
  int     irMv[NUM_IR];
  bool    fireLive[NUM_IR];
  bool    fireLatched[NUM_IR];
  // system
  uint8_t  emergency;
  bool     lockdown;
  bool     relayClosed;
  bool     anyFault;
  uint32_t uptime;
};

void protectionBegin();
void protectionGetSnapshot(Snapshot& s);
void protectionGetConfig(Config& c);
bool protectionSetConfig(const Config& c);          // false in lockdown
bool protectionReset();                             // false in lockdown
void protectionEmergency();
void protectionResetMinMax(int which, int ch);      // ch = -1 for all channels

// calibration (refused in lockdown); return OP_OK / OP_LOCKED / OP_BAD
int protectionCalVolt(int ch, float actualV);
int protectionCalCurrZero(int ch);                  // assumes NO load current
int protectionCalCurrGain(int ch, float actualA);
int protectionCalTemp(int ch, float actualC);
int protectionCalDoors();                           // doors must be closed
