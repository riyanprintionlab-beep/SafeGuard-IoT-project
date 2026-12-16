# Demo script (about 8 minutes) and viva questions

## Before you start
* Cloud site open and logged in as admin in one browser tab, a viewer account in a private window.
* Device powered and ONLINE (or `simulate_device.py --fault` running as a backup).
* GitHub repo open in another tab; the `docs/` folder ready.

## Script
1. **Problem and idea (30 s)** - monitoring power, temperature, doors and fire with local protection and a cloud dashboard.
2. **Architecture (1 min)** - show the diagram in README: sensors -> protection task -> LEDs/relay; cloud task -> HTTPS -> Flask API -> SQLite; dashboard in the browser.
3. **Hardware (1 min)** - ESP32-S2 board, divider and shunt, NTC, hall sensor, LEDs, buttons. Mention all analog inputs are on ADC1 so Wi-Fi does not disturb them.
4. **Local interface (1 min)** - connect to the device access point, show the modules, the wattage link switch, min/max and colours.
5. **Cloud dashboard (1.5 min)** - login, live values, min/max window, history chart, event log.
6. **Fault demo (1 min)** - raise a voltage over the limit (or move a magnet): LED + relay react, alarm appears in the cloud event log.
7. **Remote control (1 min)** - as admin change a limit and press Reset; show the device applying it within seconds.
8. **Authorization (30 s)** - sign in as viewer: no Settings / Admin tabs, and the API returns 403 (show the test `T08`).
9. **Quality (30 s)** - run `python -m unittest discover -v tests` (24 passed); show GitHub, README and docs; show the live URL with HTTPS.

## Likely questions
| Question | Short answer |
|---|---|
| Where is the database? | SQLite on the server: users, devices, readings, events, commands (see docs/DATABASE.md). |
| How is authentication done? | Username + password (PBKDF2 hash) -> signed JWT; devices use a per-device API key stored as a hash. |
| How is authorization done? | Roles admin / viewer checked in a decorator on every route; viewers get 403 on changes. |
| What if the internet fails? | The device keeps protecting and serves its own web page; it retries the cloud. |
| Why a separate task for the cloud? | HTTPS can block for seconds; protection runs at higher priority every 20 ms. |
| How accurate are the readings? | ADC with trimmed-mean oversampling and a calibration on the web page; limits of the ESP32 ADC are documented. |
| How do limits reach the device? | Admin saves limits (versioned); the device receives them in the reply to its next report and stores them in flash. |
| Security weaknesses? | The device does not verify the server certificate; SQLite for small scale; listed in the README. |
| How would you scale it? | PostgreSQL, MQTT or WebSockets instead of polling, one account per organisation, OTA updates. |
| Is there AI? | Not required for this project; a natural extension is anomaly detection on the stored history. |
