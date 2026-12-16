# Project planning

## 1. Problem and goal
Equipment rooms and small labs need to know about power problems, overheating, open doors and fire - even when
nobody is there. Goal: a low-cost monitor that protects locally and reports to a cloud dashboard with secure remote access.

## 2. Requirements
### Functional
| ID | Requirement | Priority |
|---|---|---|
| F1 | Measure 2 voltages (0-30 V), 2 currents (0-3.3 A), 2 temperatures, 3 door sensors, 1 fire sensor | Must |
| F2 | Latch faults, light fault LEDs, open a relay, support emergency / lockdown / reset buttons | Must |
| F3 | Local web interface in access-point and station mode (works offline) | Must |
| F4 | Show wattage, min/max, colour-coded values (normal / near limit / over limit) | Must |
| F5 | Report to a cloud server over HTTPS and store the history in a database | Must |
| F6 | Cloud login with roles (admin / viewer) | Must |
| F7 | Admin can change limits and send commands remotely | Must |
| F8 | Alarm event log and audit trail | Should |
| F9 | History charts | Should |
| F10 | User and device management in the dashboard | Should |
### Non-functional
| ID | Requirement |
|---|---|
| N1 | Fault detection must not depend on Wi-Fi or the server (separate task) |
| N2 | Passwords and device keys are never stored in plain text |
| N3 | Dashboard usable on a phone |
| N4 | Free hosting, no paid services |
| N5 | Automated tests for the API; documented; code on GitHub |

## 3. Scope
In scope: hardware design, firmware, cloud server, dashboard, documentation, tests, deployment.
Out of scope: mobile app, e-mail / SMS alerts, OTA updates, multi-tenant accounts.

## 4. Work breakdown and timeline
(Adjust the dates to match your actual progress.)
```mermaid
gantt
  title SafeGuard IoT timeline
  dateFormat YYYY-MM-DD
  section Planning
  Proposal, requirements          :done, p1, 2026-11-20, 2026-11-28
  section Hardware and firmware
  Circuit + ESP32-S2 firmware v1  :done, h1, 2026-11-28, 2026-12-04
  Single-layer PCB layout         :done, h2, 2026-12-03, 2026-12-05
  Firmware v3 (ADC1, web modules) :done, h3, 2026-12-05, 2026-12-12
  section Cloud
  Server, database, auth, API     :done, c1, 2026-12-14, 2026-12-15
  Dashboard + device uplink       :done, c2, 2026-12-14, 2026-12-15
  section Delivery
  Deployment + GitHub             :active, d1, 2026-12-15, 2026-12-16
  Hardware testing + calibration  :active, d2, 2026-12-15, 2026-12-17
  Report, demo rehearsal          :d3, 2026-12-16, 2026-12-17
```

## 5. Risks
| Risk | Impact | Mitigation |
|---|---|---|
| ESP32-S2 ADC is inaccurate with Wi-Fi on | Wrong readings | Use ADC1 only, trimmed-mean oversampling, web calibration, op-amp for the shunt |
| Free host sleeps / resets the database | Demo failure | PythonAnywhere (persistent disk); simulator script as backup |
| Hardware not ready for the demo | No live data | `tools/simulate_device.py` posts realistic data; local web UI works standalone |
| Secrets leaked on GitHub | Security | `secrets.h` and `.env` are git-ignored; keys hashed in the database |
| Short deadline | Missing features | Must / Should priorities, features built in that order |

## 6. Technology choices
* **Flask + SQLite**: small, readable, free to host, easy to explain and test.
* **JWT**: stateless login for a single-page dashboard; roles read from the database each request.
* **Plain JavaScript**: no build tools, nothing to install on the host.
* **ESP32-S2**: Wi-Fi, enough ADC1 channels, low cost.
