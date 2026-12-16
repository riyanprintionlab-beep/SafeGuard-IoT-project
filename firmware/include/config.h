#pragma once
#include <Arduino.h>

// Private values (Wi-Fi password, web password, cloud URL/key) go in include/secrets.h (git-ignored).
// Copy include/secrets.example.h to include/secrets.h and edit it.
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// ------------------------------------------------------------ channel counts
#define NUM_V     2   // 0-30 V inputs
#define NUM_I     2   // 0-3.3 A inputs (0.1 ohm shunt)
#define NUM_T     2   // NTC thermistors
#define NUM_DOOR  3   // 49E hall sensors
#define NUM_IR    1   // IR-LED fire detector

// ------------------------------------------------------------------ pins
// All 10 ADC1 pins (GPIO1-10) are used: safe to read while Wi-Fi is running.
const uint8_t PIN_VOLT[NUM_V]    = {1, 2};
const uint8_t PIN_CURR[NUM_I]    = {3, 4};
const uint8_t PIN_NTC[NUM_T]     = {5, 6};
const uint8_t PIN_HALL[NUM_DOOR] = {7, 8, 9};
const uint8_t PIN_IR[NUM_IR]     = {10};

const uint8_t PIN_LED_V[NUM_V]       = {12, 13};   // over/under voltage fault
const uint8_t PIN_LED_I[NUM_I]       = {14, 15};   // overcurrent fault
const uint8_t PIN_LED_T[NUM_T]       = {16, 17};   // over-temperature / sensor fault
const uint8_t PIN_LED_DOOR[NUM_DOOR] = {21, 38, 39};

#define PIN_BTN_EMERGENCY 33   // buttons wired to GND, internal pull-up used
#define PIN_BTN_RESET     34
#define PIN_BTN_LOCKDOWN  35

#define PIN_RELAY -1           // optional relay (opens on any fault), -1 = unused

// ------------------------------------------------------- front-end scaling
// ESP32-S2 ADC (11 dB): keep every input below ~2.4 V.
#define VOLT_DIVIDER   13.0f   // 120k (top) / 10k (bottom): 30 V -> 2.3 V
#define SHUNT_OHMS     0.10f   // low-side shunt: 3.3 A -> 0.33 V
#define CURR_AMP_GAIN  1.0f    // set to the op-amp gain if you add one (recommended: 5-7)

// NTC to GND, pull-up to 3V3, read with the ADC. Readings below ~5 degC saturate the ADC
// (node > 2.45 V) and are reported as a sensor/range fault.
#define NTC_R0         10000.0f
#define NTC_BETA       3950.0f
#define NTC_T0_K       298.15f
#define NTC_PULLUP     10000.0f
#define NTC_VCC_MV     3300.0f
#define NTC_MV_MIN     40
#define NTC_MV_MAX     2450

// -------------------------------------------------------------- timing
#define SAMPLE_PERIOD_MS 20
#define DEBOUNCE_MS      30
#define ESP_SAMPLES      32      // ADC samples per channel (trimmed mean)
#define SMOOTH_ALPHA     0.30f   // display / fault smoothing of V, I, T

// colours on the web page: value is "near the limit" inside this fraction of the limit
#define WARN_FRAC        0.10f

// --------------------------------------------------------- default limits
#define DEFAULT_UV      4.5f
#define DEFAULT_OV      28.0f
#define DEFAULT_OC      3.0f
#define DEFAULT_TEMP_HI 60.0f
#define DEFAULT_MAG_MV  100
#define DEFAULT_IR_MV   150

// ------------------------------------------------------------------ WiFi
#ifndef STA_SSID
#define STA_SSID   "YOUR_WIFI_NAME"     // leave "" to run AP only
#endif
#ifndef STA_PASS
#define STA_PASS   "YOUR_WIFI_PASSWORD"
#endif
#define AP_SSID    "SafeGuard-IoT"
#ifndef AP_PASS
#define AP_PASS    "safeguard123"       // min 8 characters
#endif
#define HOSTNAME   "safeguard"          // http://safeguard.local

// ------------------------------------------------------------ cloud server
// The device reports to the cloud server every CLOUD_INTERVAL_MS and receives limits / commands in the reply.
// Leave CLOUD_URL empty ("") to run local-only. Create the device in the dashboard (Admin tab) to get its key.
#ifndef CLOUD_URL
#define CLOUD_URL          ""     // e.g. "https://yourname.pythonanywhere.com/api/device/ingest"
#endif
#ifndef CLOUD_DEVICE_KEY
#define CLOUD_DEVICE_KEY   "PASTE-DEVICE-API-KEY-HERE"
#endif
#define CLOUD_INTERVAL_MS  5000
#define FW_VERSION         "3.1"

#define WEB_AUTH_ENABLED 1
#define WEB_USER   "admin"
#ifndef WEB_PASS
#define WEB_PASS   "admin"              // CHANGE THIS
#endif
