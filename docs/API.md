# REST API

All bodies are JSON. Errors look like `{"error": "message"}`.
"JWT" = header `Authorization: Bearer <token>` from `/api/auth/login`.

| Method | Path | Auth | Description |
|---|---|---|---|
| GET | `/health` | none | Liveness check |
| POST | `/api/auth/login` | none | `{username,password}` -> `{token, role, username}` (429 after 5 failures) |
| GET | `/api/auth/me` | JWT | Current user |
| POST | `/api/auth/password` | JWT | `{old,new}` change own password |
| GET | `/api/users` | admin | List users |
| POST | `/api/users` | admin | `{username,password,role}` (password 8+ chars) |
| DELETE | `/api/users/<id>` | admin | Delete a user (not yourself) |
| GET | `/api/devices` | JWT | Devices with online status |
| POST | `/api/devices` | admin | `{name}` -> `{id, api_key}` (key shown once) |
| DELETE | `/api/devices/<id>` | admin | Delete device and its history |
| POST | `/api/device/ingest` | `X-Device-Key` | Device report; reply carries new limits and one queued command |
| GET | `/api/devices/<id>/summary?hours=24` | JWT | Latest values, min/max over the window, alarms, limits |
| GET | `/api/devices/<id>/history?metric=v1&hours=24` | JWT | Averaged time series (`v1 v2 i1 i2 w1 w2 t1 t2`) |
| GET | `/api/devices/<id>/events?limit=50` | JWT | Alarm and audit log |
| PUT | `/api/devices/<id>/config` | admin | Partial limits, validated, bumps the config version |
| POST | `/api/devices/<id>/commands` | admin | `{cmd: reset / emergency / clear_minmax}` |

## Device report (`POST /api/device/ingest`)
```json
{"fw":"3.1","cfg_ver":0,"v":[12.1,5.0],"i":[1.2,0.4],"w":[14.5,2.0],"t":[35.2,null],
 "d":[0,1,0],"ir":20,"emg":0,"lock":0,"alarms":["V1_OVER","DOOR2"],
 "cfg":{"v0uv":4.5,"v0ov":28,"i0oc":3.0,"...":"..."}}
```
Reply: `{"ok":1,"cfg_ver":3,"v0uv":6.0,"v0ov":24.0,"...":"...","cmd":"reset"}`
(`limits` are only included when `cfg_ver` on the server is newer than the device's; `cmd` only when one is queued.)

## Limit keys
`v0en v0uv v0ov v1...` voltage, `i0en i0oc` current (A), `w0lim` power (W, 0 = off),
`t0en t0hi` temperature (C), `d0en d0trip` door (mV), `ir` fire level (mV).
Channel numbers in keys are zero based (0 = channel 1).
