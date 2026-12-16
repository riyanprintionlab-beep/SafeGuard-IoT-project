#pragma once
#include "config.h"

struct VoltCfg { bool en; float uv; float ov; float gain; };
struct CurrCfg { bool en; float oc; float gain; float offset; };   // offset in A
struct TempCfg { bool en; float hi; float offset; };               // offset in degC
struct DoorCfg { bool en; int trip; };                             // trip in mV

struct Config {
  uint32_t magic;
  VoltCfg v[NUM_V];
  CurrCfg i[NUM_I];
  TempCfg t[NUM_T];
  DoorCfg d[NUM_DOOR];
  int     irThr;          // fire trip level (mV)
  float   wlim[NUM_V];    // power limit per channel (W) for the colours, 0 = off
  uint32_t cloudVer;      // version of the last limits pushed from the cloud server
};

void settingsDefaults(Config& c);
void settingsLoad(Config& c);
void settingsSave(const Config& c);
