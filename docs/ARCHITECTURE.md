# System architecture

## Components
| Component | Technology | Responsibility |
|---|---|---|
| Device firmware | ESP32-S2, Arduino framework, FreeRTOS | Measure, protect, local UI, report to cloud |
| Local web server | ESP32 `WebServer` | Works without internet (AP + station mode) |
| Cloud API | Python 3, Flask | Authentication, storage, alarms, remote control |
| Database | SQLite (stdlib `sqlite3`) | Users, devices, readings, events, commands |
| Dashboard | HTML + JavaScript (no libraries) | Live view, charts, settings, administration |

## Data flow
```mermaid
sequenceDiagram
  participant A as Admin (browser)
  participant S as Cloud server
  participant D as ESP32-S2 device
  A->>S: PUT /api/devices/1/config (JWT, admin)
  A->>S: POST /api/devices/1/commands {"cmd":"reset"}
  loop every 5 s
    D->>S: POST /api/device/ingest (X-Device-Key) readings, alarms, cfg_ver
    S->>S: validate, store reading, log alarm changes
    S-->>D: {cfg_ver, new limits if newer, cmd if queued}
    D->>D: apply limits (saved in flash), run command
  end
  A->>S: GET /api/devices/1/summary (JWT)
  S-->>A: latest values, min/max, alarms
```

## Device software structure
```mermaid
flowchart TB
  subgraph Tasks
    PT["protection task (priority 3, every 20 ms)"]
    LP["Arduino loop: local web server"]
    CT["cloud task (priority 1, every 5 s)"]
  end
  PT --> SN[("Snapshot + Config (mutex protected)")]
  LP --> SN
  CT --> SN
  PT --> HW["ADC1 sensors, LEDs, buttons, relay"]
  SN -.saved in.-> NVS[("Flash (NVS)")]
```
* The protection task never waits for the network, so a slow Wi-Fi or server cannot delay fault detection.
* The cloud task runs separately because an HTTPS request can block for seconds.

## Security design
| Threat | Mitigation |
|---|---|
| Password theft from the database | Passwords stored as salted PBKDF2-SHA256 hashes; device keys stored as SHA-256 hashes |
| Brute-force login | 5 failed logins per 5 minutes per IP, then HTTP 429 |
| Stolen / forged / expired token | HS256 signed JWT, 8 h expiry, user re-checked in the database on every request |
| Privilege escalation | Role checked on every route by the `login_required("admin")` decorator; viewers get HTTP 403 |
| SQL injection | Only parameterised queries; column names come from a whitelist |
| Fake device | Ingest needs the per-device `X-Device-Key`; user tokens are rejected there |
| Bad / hostile device data | Type and range validation, alarm codes whitelisted by regex, 16 KB request limit |
| Eavesdropping | HTTPS when hosted (PythonAnywhere / Render provide certificates) |
| Clickjacking / sniffing | `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff` |

Limitations: the ESP32 does not verify the server certificate (`setInsecure`), and the JWT is kept in
`sessionStorage` (cleared when the tab closes).
