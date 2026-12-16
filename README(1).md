# SafeGuard IoT

**Power, temperature, door and fire monitoring with a cloud dashboard.**
An ESP32-S2 device measures voltage, current, wattage, temperature, door (magnetic) sensors and a fire detector,
protects the equipment locally (LEDs, relay, buttons) and reports to a cloud server. The server stores the history
in a database, logs alarms, and offers a web dashboard with **login and roles** (admin / viewer) where admins can
change limits and send commands back to the device.

ICT Lab - Final Semester Project.

| Project information | |
|---|---|
| Course | ICT Lab (final semester project, 40% of course marks) |
| Submission deadline | 17 December 2026, 23:59 |
| Student | *(add your name and roll number)* |
| GitHub repository | *(add the link after you push)* |
| Live server | *(add the link after you deploy, e.g. https://YOUR-USER.pythonanywhere.com)* |
| Demo accounts | Created by you on the server; the passwords are given to the examiner privately and are **not stored in this repository** |

## Features
| Area | What it does |
|---|---|
| Device (ESP32-S2) | 2 voltage (0-30 V), 2 current (0-3.3 A, 0.1 ohm shunt), 2 NTC thermistors, 3 hall door sensors, 1 IR fire detector, all on ADC1 pins |
| Local protection | Latched faults, emergency / lockdown / reset buttons, fault LEDs, optional relay, works with no internet |
| Local web UI | Wi-Fi access point **and** station mode; modules by measurement type, wattage link switch, min/max, colour coded values, calibration |
| Cloud server | Flask REST API, SQLite database, JWT login, admin/viewer roles, device API keys, alarm event log, 30-day history |
| Cloud dashboard | Live values with min/max over 1 h / 24 h / 7 d, history charts, event log, remote limits and commands, user + device management |
| Security | Hashed passwords and device keys, signed tokens, login throttling, role checks on every route, input validation, parameterised SQL |

## Architecture
```mermaid
flowchart LR
  subgraph Device["ESP32-S2 device"]
    S["Sensors: 2xV, 2xI, 2xNTC, 3xHall, 1xIR"] --> P[Protection task]
    P --> O["LEDs / relay / buttons"]
    P --> W["Local web server + REST API"]
    P --> C[Cloud task]
  end
  C -- "HTTPS POST /api/device/ingest (X-Device-Key)" --> API
  subgraph Cloud["Cloud server (Flask)"]
    API["REST API + authentication"] --> DB[("SQLite database")]
    DASH["Dashboard (HTML/JS)"] --> API
  end
  U["Admin / viewer browser"] -- "HTTPS + JWT" --> DASH
```
More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/DATABASE.md](docs/DATABASE.md), [docs/API.md](docs/API.md).

## Repository layout
```
server/     Flask API + dashboard + tests         (deploy this)
firmware/   ESP32-S2 PlatformIO project           (flash this)
tools/      simulate_device.py - fake device for demos / testing
docs/       planning, design, API, test plan, deployment, demo script
```

## Quick start (server on your PC)
```bash
cd server
python -m venv venv && source venv/bin/activate        # Windows: venv\Scripts\activate
pip install -r requirements.txt
export ADMIN_PASSWORD='choose-a-password' SEED_DEVICE_KEY='choose-a-device-key' SECRET_KEY='long-random-text'
python app.py                                          # http://127.0.0.1:5000
```
Sign in as `admin` with the password you set. Without `ADMIN_PASSWORD` a random one is printed on first start.

Try it without hardware:
```bash
python tools/simulate_device.py --url http://127.0.0.1:5000 --key choose-a-device-key --interval 2 --fault
```

## Secrets: nothing private is published
| Secret | Where it lives | In the repository? |
|---|---|---|
| Server admin password, token secret, device key | Environment variables on the server (or a local `server/.env`) | No - only placeholders in `server/.env.example` |
| Device Wi-Fi / web passwords, cloud URL and key | `firmware/include/secrets.h` | No - git-ignored, only `secrets.example.h` is published |
| User passwords and device keys in the database | Stored as hashes; the database file is git-ignored | No |
| Passwords used by the automated tests | Generated randomly at every run | No |

Before every push run `python tools/check_secrets.py`; it fails if any of your real secret values appears in a
published file. Result of the scan: [docs/test_results/secret_scan.txt](docs/test_results/secret_scan.txt).

## Tests
```bash
cd server && python -m unittest discover -v tests      # 24 automated tests
```
See [docs/TEST_PLAN.md](docs/TEST_PLAN.md); real run logs are in [docs/test_results/](docs/test_results/).

## Deploy to a live server
Step by step for PythonAnywhere (free, persistent database, HTTPS) and Render: [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

## Flash the device
Open `firmware/` in VS Code with the PlatformIO extension, copy `include/secrets.example.h` to `include/secrets.h`
(git-ignored, the build fails without it), fill in your passwords, Wi-Fi, cloud URL and device key, then Build / Upload. Wiring and calibration: [docs/FIRMWARE.md](docs/FIRMWARE.md).

## Roles
| Action | viewer | admin |
|---|---|---|
| View dashboard, history, events | yes | yes |
| Change limits, send commands (reset / emergency) | no | yes |
| Manage users and devices | no | yes |

## Known limitations / future work
* The ESP32-S2 ADC is not precision-grade; calibrate on the web page and add an op-amp for the shunt.
* The device skips TLS certificate verification (`setInsecure`); pin the server certificate for production.
* SQLite is used for simplicity; switch to PostgreSQL for many devices.
* Possible extension: anomaly detection on the stored history (AI), e-mail / Telegram alerts, OTA firmware updates.

## Marking criteria
How each requirement of the assignment is met: [docs/MARKING_CHECKLIST.md](docs/MARKING_CHECKLIST.md).
