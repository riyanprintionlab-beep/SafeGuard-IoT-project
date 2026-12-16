#!/usr/bin/env python3
"""Fake SafeGuard device: posts realistic readings to the cloud server (demo / load test / no hardware needed).

  python simulate_device.py --url http://127.0.0.1:5000 --key YOUR_DEVICE_KEY
  python simulate_device.py --url https://you.pythonanywhere.com --key KEY --interval 5 --fault
Obeys limits and commands sent back by the server, like the real firmware does."""
import argparse
import math
import random
import sys
import time

import requests


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--url", required=True, help="server base URL, e.g. http://127.0.0.1:5000")
    ap.add_argument("--key", required=True, help="device API key")
    ap.add_argument("--interval", type=float, default=5.0)
    ap.add_argument("--count", type=int, default=0, help="stop after N reports (0 = forever)")
    ap.add_argument("--fault", action="store_true", help="periodically raise a door and an overvoltage alarm")
    a = ap.parse_args()

    cfg = {"v0uv": 4.5, "v0ov": 28.0, "v1uv": 4.5, "v1ov": 28.0, "i0oc": 3.0, "i1oc": 3.0,
           "t0hi": 60.0, "t1hi": 60.0, "d0trip": 100, "d1trip": 100, "d2trip": 100, "ir": 150}
    ver, emergency, n = 0, 0, 0
    while True:
        t = time.time()
        v = [12 + 1.5 * math.sin(t / 20) + random.uniform(-.05, .05), 5 + 0.2 * math.sin(t / 15) + random.uniform(-.02, .02)]
        i = [1.2 + 0.6 * math.sin(t / 25) + random.uniform(-.02, .02), 0.4 + 0.1 * math.sin(t / 10)]
        w = [v[0] * i[0], v[1] * i[1]]
        temp = [35 + 5 * math.sin(t / 60) + random.uniform(-.1, .1), 28 + 2 * math.sin(t / 45)]
        doors = [0, 0, 0]
        alarms = []
        if a.fault and int(t / 30) % 2 == 1:
            doors[1] = 1
            v[0] = cfg["v0ov"] + 1.0
        if v[0] > cfg["v0ov"]:
            alarms.append("V1_OVER")
        if v[0] < cfg["v0uv"]:
            alarms.append("V1_UNDER")
        if doors[1]:
            alarms.append("DOOR2")
        if i[0] > cfg["i0oc"]:
            alarms.append("I1_OC")
        if emergency:
            alarms.append("EMERGENCY")
        body = {"fw": "sim", "cfg_ver": ver, "v": v, "i": i, "w": w, "t": temp, "d": doors, "ir": 20,
                "emg": emergency, "lock": 0, "alarms": alarms, "cfg": cfg}
        try:
            r = requests.post(a.url.rstrip("/") + "/api/device/ingest", json=body,
                              headers={"X-Device-Key": a.key}, timeout=10)
            if r.status_code != 200:
                print("server said", r.status_code, r.text.strip())
            else:
                reply = r.json()
                if reply.get("cfg_ver", 0) > ver:
                    cfg.update({k: v_ for k, v_ in reply.items() if k in cfg or k[:1] in "vitdw"})
                    ver = reply["cfg_ver"]
                    print("applied limits version", ver)
                cmd = reply.get("cmd")
                if cmd:
                    print("command received:", cmd)
                    emergency = 3 if cmd == "emergency" else (0 if cmd == "reset" else emergency)
                n += 1
                print(f"#{n} sent  V1={v[0]:.2f}  I1={i[0]:.2f}  alarms={alarms}")
        except requests.RequestException as e:
            print("network error:", e)
        if a.count and n >= a.count:
            break
        time.sleep(a.interval)


if __name__ == "__main__":
    sys.exit(main())
