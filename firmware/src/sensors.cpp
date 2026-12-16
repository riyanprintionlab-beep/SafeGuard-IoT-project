#include "sensors.h"

// Trimmed mean: sort the samples, drop the lowest and highest eighth, average the rest.
// This removes most of the Wi-Fi induced spikes of the ESP32-S2 ADC.
static int readMv(uint8_t pin) {
  int s[ESP_SAMPLES];
  for (int k = 0; k < ESP_SAMPLES; k++) s[k] = (int)analogReadMilliVolts(pin);
  for (int a = 1; a < ESP_SAMPLES; a++) {          // insertion sort
    int x = s[a], b = a - 1;
    while (b >= 0 && s[b] > x) { s[b + 1] = s[b]; b--; }
    s[b + 1] = x;
  }
  const int trim = ESP_SAMPLES / 8;
  long sum = 0;
  for (int k = trim; k < ESP_SAMPLES - trim; k++) sum += s[k];
  return (int)(sum / (ESP_SAMPLES - 2 * trim));
}

void sensorsBegin() {
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}

void sensorsRead(SensorReadings& r) {
  for (int k = 0; k < NUM_V; k++)    r.vMv[k]    = readMv(PIN_VOLT[k]);
  for (int k = 0; k < NUM_I; k++)    r.iMv[k]    = readMv(PIN_CURR[k]);
  for (int k = 0; k < NUM_T; k++)    r.tMv[k]    = readMv(PIN_NTC[k]);
  for (int k = 0; k < NUM_DOOR; k++) r.hallMv[k] = readMv(PIN_HALL[k]);
  for (int k = 0; k < NUM_IR; k++)   r.irMv[k]   = readMv(PIN_IR[k]);
}
