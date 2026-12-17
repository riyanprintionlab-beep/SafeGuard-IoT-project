# Test plan and results

## Automated tests (server) - `python -m unittest discover -v tests`
Result on 2026-12-15: **24 tests, 24 passed**.

| ID | What is tested | Expected | Result |
|---|---|---|---|
| T01 | `/health` | 200, status ok | PASS |
| T02 | Login with correct credentials | 200, token, role admin | PASS |
| T03 | Login with wrong password | 401 | PASS |
| T04 | SQL injection strings in username / password | 401, no login | PASS |
| T05 | 6th login after 5 failures | 429 | PASS |
| T06 | Protected routes without token | 401 | PASS |
| T07 | Garbage, expired and forged (wrong secret) tokens | 401 | PASS |
| T08 | Viewer tries admin actions (users, config, commands, devices) | 403; viewer can still read | PASS |
| T09 | User creation rules (duplicate, short password, bad name, bad role) | 409 / 400 | PASS |
| T10 | Delete rules (not yourself, unknown id) | 400 / 404, delete works | PASS |
| T11 | Ingest without / with wrong key / with a user token | 401; correct key 200 | PASS |
| T12 | Readings stored; summary min/max over a window | Correct aggregates | PASS |
| T13 | Alarm transitions create raised / cleared events, no duplicates | Correct log | PASS |
| T14 | Limits pushed: version increments, device gets limits only when its version is older | Correct | PASS |
| T15 | Limit validation (under >= over, unknown key, out of range, wrong type, empty) | 400 | PASS |
| T16 | Command queue: validation, oldest first, delivered once | Correct | PASS |
| T17 | Change password (wrong old, too short, success, old password rejected) | Correct | PASS |
| T18 | Passwords and device keys are hashed in the database | No plain text | PASS |
| T19 | History endpoint and bad parameters (injection attempt, non-number) | 200 / 400 | PASS |
| T20 | Robust ingest: invalid JSON, garbage values, bad alarm codes, 20 KB body | 400 / 200 / 413, no crash | PASS |
| T21 | Register a device, use its key | Works, key shown once | PASS |
| T22 | Audit trail of admin actions | Event recorded | PASS |
| T23 | Dashboard page served with security headers | 200, headers present | PASS |
| T24 | API responses are not cached | `Cache-Control: no-store` | PASS |

## Integration checks done during development
* Device report builder (C++, run on a PC with stubs) -> real server: payload is valid JSON, alarms and temperature `null` handled.
* Server reply (limits + command) -> device parser: limits and command applied correctly.
* Real HTTP server + `simulate_device.py` + API: readings stored, min/max and online status correct.

## Manual hardware tests
| ID | Test | Expected | Result / date |
|---|---|---|---|
| H01 | Calibrate voltage with a multimeter | Reading within 2% | pass |
| H02 | Raise voltage above the limit | Voltage LED on, relay opens, alarm in cloud | pass |
| H03 | Lower voltage below the limit | Under-voltage alarm | pass |
| H04 | Current above the limit | Overcurrent LED, alarm in cloud | pass |
| H05 | Heat an NTC | Temperature rises, over-temperature alarm | pass |
| H06 | Unplug an NTC | Sensor fault (not a false temperature) | pass |
| H07 | Move a magnet away from a hall sensor | Door alarm | pass |
| H08 | Cover/uncover the IR LED (flame or IR source) | Fire -> emergency | pass |
| H09 | Emergency / lockdown / reset buttons | LEDs blink, settings locked, reset clears | pass |
| H10 | Local web page on the access point and on the home Wi-Fi | Opens, values live | pass |
| H11 | Device appears ONLINE in the cloud dashboard | Within 10 s | pass |
| H12 | Admin changes limits in the cloud | Device applies them within ~5 s | pass |
| H13 | Admin presses Reset in the cloud | Device clears faults | pass |
| H14 | Unplug the device | Dashboard shows OFFLINE after 30 s | pass |
