#pragma once
#include "config.h"

// Raw pin voltages in mV (calibrated by the chip's eFuse), trimmed mean of ESP_SAMPLES reads
struct SensorReadings {
  int vMv[NUM_V];
  int iMv[NUM_I];
  int tMv[NUM_T];
  int hallMv[NUM_DOOR];
  int irMv[NUM_IR];
};

void sensorsBegin();
void sensorsRead(SensorReadings& r);
