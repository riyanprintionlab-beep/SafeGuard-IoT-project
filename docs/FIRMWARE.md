# Device: hardware and firmware

## Pin map (ESP32-S2-Saola-1, all 10 ADC1 pins used)
| Function | GPIO |
|---|---|
| Voltage 1-2 (0-30 V, 120k/10k divider + 100 nF) | 1, 2 |
| Current 1-2 (0.1 ohm low-side shunt, 1k + 100 nF filter) | 3, 4 |
| NTC 1-2 (10k NTC to GND, 10k pull-up to 3V3, 100 nF) | 5, 6 |
| Hall 49E 1-3 | 7, 8, 9 |
| IR fire LED (anode to pin, cathode GND, ~1 Mohm across) | 10 |
| Voltage-fault LEDs 1-2 | 12, 13 |
| Overcurrent LEDs 1-2 | 14, 15 |
| Over-temperature LEDs 1-2 | 16, 17 |
| Door LEDs 1-3 | 21, 38, 39 |
| Emergency / reset / lockdown buttons (to GND) | 33 / 34 / 35 |
| Optional relay | `PIN_RELAY` in `config.h` |

## Build
VS Code + PlatformIO. Copy `include/secrets.example.h` to `include/secrets.h` and set Wi-Fi, local web password,
`CLOUD_URL` and `CLOUD_DEVICE_KEY`. Build, upload, open the serial monitor (115200).

## Source files
| File | Role |
|---|---|
| `config.h` | Pins, scaling constants, default limits, Wi-Fi / cloud settings |
| `sensors.*` | ADC reading: 32 samples, trimmed mean, eFuse-calibrated millivolts |
| `protection.*` | FreeRTOS task: conversions, smoothing, min/max, faults, LEDs, relay, buttons, calibration |
| `settings.*` | Limits and calibration saved in flash (NVS) |
| `web_portal.*`, `web_page.h` | Local web server (AP + station), REST API, dashboard page |
| `cloud.*` | Background task: report to the cloud, apply limits and commands |
| `main.cpp` | Setup and loop |

## Local web page
* Link switch off: Voltage, Current, Temperature, Door sensors, Fire detector modules.
* Link switch on: Channel 1 / Channel 2 (voltage, current, wattage).
* Now / Min / Max for voltage, current, wattage and temperature; white = normal, yellow = within 10% of a limit, red = at or over.

## Calibration
1. Voltage: apply a known voltage, type the multimeter value, press Set.
2. Current: no load -> Zero; known load -> type amps -> Set.
3. Temperature: type the real temperature -> Set.
4. Doors: close all doors -> Recalibrate.

## Behaviour
* Faults latch until Reset (button, local web page or cloud). Emergency (button / fire / remote) flashes all LEDs fast;
  lockdown (button) flashes slowly and blocks settings changes until the physical Reset button is pressed.
* The relay opens on any fault, emergency or lockdown.
* If the cloud is unreachable the device keeps protecting and serving the local page; it simply retries.

## ADC notes
The ESP32-S2 ADC is poor below about 0.1 V and above about 2.4 V. The shunt signal (0.33 V at 3.3 A) benefits from an
op-amp (set `CURR_AMP_GAIN`). NTC readings below about 5 C saturate and are reported as a sensor fault.
