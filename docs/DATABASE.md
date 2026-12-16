# Database design (SQLite)

```mermaid
erDiagram
  USERS {
    int id PK
    string username UK
    string pw_hash
    string role "admin or viewer"
    int created_at
  }
  DEVICES {
    int id PK
    string name
    string key_hash UK
    int created_at
    int last_seen
    string last_alarms "JSON list"
    string reported_cfg "JSON, limits used by the device"
    string desired_cfg "JSON, limits set by the admin"
    int cfg_version
  }
  READINGS {
    int id PK
    int device_id FK
    int ts "unix seconds"
    real v1
    real v2
    real i1
    real i2
    real w1
    real w2
    real t1
    real t2
    int door1
    int door2
    int door3
    int ir_mv
    int emergency
    int lockdown
  }
  EVENTS {
    int id PK
    int device_id FK
    int ts
    string level "alarm or info"
    string code
    string message
  }
  COMMANDS {
    int id PK
    int device_id FK
    string cmd "reset, emergency, clear_minmax"
    string created_by
    int created_at
    int delivered_at
  }
  DEVICES ||--o{ READINGS : "reports"
  DEVICES ||--o{ EVENTS : "logs"
  DEVICES ||--o{ COMMANDS : "receives"
```

| Table | Purpose |
|---|---|
| `users` | Dashboard accounts and roles |
| `devices` | Registered ESP32 devices, hashed API key, last seen, current alarms, limits (reported by the device / desired by the admin) |
| `readings` | Time series of all measurements (one row per report) |
| `events` | Alarm raised / cleared transitions and an audit trail of admin actions |
| `commands` | Queue of remote commands, delivered once with the next report |

Design notes
* Index `idx_readings_dev_ts (device_id, ts)` makes the history and min/max queries fast.
* Old readings and events are deleted after `RETENTION_DAYS` (default 30).
* History charts use SQL `GROUP BY ts/bucket` with `AVG()` so a 7-day chart returns about 400 points.
* `ON DELETE CASCADE` removes a device's data when the device is deleted.
