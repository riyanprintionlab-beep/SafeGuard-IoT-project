"""Automated tests for the SafeGuard IoT server.   Run:  python -m unittest discover -v tests"""
import json
import os
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))

import jwt  # noqa: E402

import auth  # noqa: E402
from app import create_app  # noqa: E402

DEVICE_KEY = "test-device-key-123"


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.environ["ADMIN_PASSWORD"] = "AdminPass123"
        os.environ["SEED_DEVICE_KEY"] = DEVICE_KEY
        auth._FAILS.clear()
        self.app = create_app({"DATABASE_PATH": os.path.join(self.tmp.name, "t.db"),
                               "SECRET_KEY": "unit-test-secret", "TESTING": True})
        self.c = self.app.test_client()
        self.admin = self.login("admin", "AdminPass123")

    def tearDown(self):
        self.tmp.cleanup()

    def login(self, u, p):
        r = self.c.post("/api/auth/login", json={"username": u, "password": p})
        return r.get_json()["token"] if r.status_code == 200 else None

    def H(self, token):
        return {"Authorization": f"Bearer {token}"}

    def make_viewer(self, name="viewer1", pw="ViewerPass1"):
        r = self.c.post("/api/users", json={"username": name, "password": pw, "role": "viewer"},
                        headers=self.H(self.admin))
        self.assertEqual(r.status_code, 201)
        return self.login(name, pw)

    def ingest(self, body=None, key=DEVICE_KEY):
        body = body if body is not None else {}
        return self.c.post("/api/device/ingest", json=body, headers={"X-Device-Key": key})

    def sample(self, **kw):
        d = {"cfg_ver": 0, "v": [12.0, 5.0], "i": [1.0, 0.5], "w": [12.0, 2.5], "t": [30.0, 40.0],
             "d": [0, 0, 0], "ir": 20, "emg": 0, "lock": 0, "alarms": []}
        d.update(kw)
        return d


class AuthTests(Base):
    def test_T01_health(self):
        r = self.c.get("/health")
        self.assertEqual(r.status_code, 200)
        self.assertEqual(r.get_json()["status"], "ok")

    def test_T02_login_ok(self):
        r = self.c.post("/api/auth/login", json={"username": "admin", "password": "AdminPass123"})
        self.assertEqual(r.status_code, 200)
        self.assertEqual(r.get_json()["role"], "admin")
        self.assertTrue(r.get_json()["token"])

    def test_T03_login_wrong_password(self):
        r = self.c.post("/api/auth/login", json={"username": "admin", "password": "nope"})
        self.assertEqual(r.status_code, 401)

    def test_T04_sql_injection_login(self):
        for u, p in [("admin' OR '1'='1", "x"), ("admin'--", "x"), ("' OR 1=1 --", "' OR 1=1 --")]:
            r = self.c.post("/api/auth/login", json={"username": u, "password": p})
            self.assertEqual(r.status_code, 401)

    def test_T05_login_throttling(self):
        for _ in range(5):
            self.assertEqual(self.c.post("/api/auth/login", json={"username": "admin", "password": "bad"}).status_code, 401)
        r = self.c.post("/api/auth/login", json={"username": "admin", "password": "AdminPass123"})
        self.assertEqual(r.status_code, 429)

    def test_T06_no_token(self):
        for path in ("/api/devices", "/api/users", "/api/auth/me"):
            self.assertEqual(self.c.get(path).status_code, 401)

    def test_T07_bad_and_expired_token(self):
        self.assertEqual(self.c.get("/api/auth/me", headers=self.H("garbage")).status_code, 401)
        expired = jwt.encode({"sub": "admin", "role": "admin", "uid": 1, "exp": int(time.time()) - 10},
                             "unit-test-secret", algorithm="HS256")
        self.assertEqual(self.c.get("/api/auth/me", headers=self.H(expired)).status_code, 401)
        forged = jwt.encode({"sub": "admin", "role": "admin", "uid": 1, "exp": int(time.time()) + 600},
                            "wrong-secret", algorithm="HS256")
        self.assertEqual(self.c.get("/api/auth/me", headers=self.H(forged)).status_code, 401)

    def test_T17_change_password(self):
        h = self.H(self.admin)
        self.assertEqual(self.c.post("/api/auth/password", json={"old": "bad", "new": "NewPassword1"}, headers=h).status_code, 403)
        self.assertEqual(self.c.post("/api/auth/password", json={"old": "AdminPass123", "new": "short"}, headers=h).status_code, 400)
        self.assertEqual(self.c.post("/api/auth/password", json={"old": "AdminPass123", "new": "NewPassword1"}, headers=h).status_code, 200)
        self.assertIsNotNone(self.login("admin", "NewPassword1"))
        self.assertIsNone(self.login("admin", "AdminPass123"))

    def test_T18_secrets_are_hashed(self):
        import sqlite3
        con = sqlite3.connect(self.app.config["DATABASE_PATH"])
        pw = con.execute("SELECT pw_hash FROM users WHERE username='admin'").fetchone()[0]
        key = con.execute("SELECT key_hash FROM devices").fetchone()[0]
        self.assertNotIn("AdminPass123", pw)
        self.assertTrue(pw.startswith("pbkdf2:"))
        self.assertNotEqual(key, DEVICE_KEY)
        self.assertEqual(len(key), 64)


class PageTests(Base):
    def test_T23_dashboard_served(self):
        r = self.c.get("/")
        self.assertEqual(r.status_code, 200)
        self.assertIn(b"SafeGuard IoT", r.data)
        self.assertEqual(r.headers.get("X-Content-Type-Options"), "nosniff")
        r.close()

    def test_T24_api_not_cached(self):
        r = self.c.get("/api/devices", headers=self.H(self.admin))
        self.assertEqual(r.headers.get("Cache-Control"), "no-store")


class RoleTests(Base):
    def test_T08_viewer_is_read_only(self):
        v = self.make_viewer()
        h = self.H(v)
        self.assertEqual(self.c.get("/api/devices", headers=h).status_code, 200)
        self.assertEqual(self.c.get("/api/devices/1/summary", headers=h).status_code, 200)
        self.assertEqual(self.c.get("/api/users", headers=h).status_code, 403)
        self.assertEqual(self.c.post("/api/users", json={"username": "x" * 5, "password": "Password123"}, headers=h).status_code, 403)
        self.assertEqual(self.c.put("/api/devices/1/config", json={"v0uv": 5}, headers=h).status_code, 403)
        self.assertEqual(self.c.post("/api/devices/1/commands", json={"cmd": "reset"}, headers=h).status_code, 403)
        self.assertEqual(self.c.post("/api/devices", json={"name": "n"}, headers=h).status_code, 403)

    def test_T09_user_management(self):
        h = self.H(self.admin)
        self.make_viewer("alice", "AlicePass123")
        dup = self.c.post("/api/users", json={"username": "ALICE", "password": "AlicePass123", "role": "viewer"}, headers=h)
        self.assertEqual(dup.status_code, 409)
        self.assertEqual(self.c.post("/api/users", json={"username": "bob", "password": "short", "role": "viewer"}, headers=h).status_code, 400)
        self.assertEqual(self.c.post("/api/users", json={"username": "b!", "password": "LongPassword1", "role": "viewer"}, headers=h).status_code, 400)
        self.assertEqual(self.c.post("/api/users", json={"username": "bobby", "password": "LongPassword1", "role": "root"}, headers=h).status_code, 400)

    def test_T10_delete_user_rules(self):
        h = self.H(self.admin)
        self.make_viewer("carol", "CarolPass123")
        users = self.c.get("/api/users", headers=h).get_json()
        admin_id = [u for u in users if u["username"] == "admin"][0]["id"]
        carol_id = [u for u in users if u["username"] == "carol"][0]["id"]
        self.assertEqual(self.c.delete(f"/api/users/{admin_id}", headers=h).status_code, 400)
        self.assertEqual(self.c.delete(f"/api/users/{carol_id}", headers=h).status_code, 200)
        self.assertEqual(self.c.delete(f"/api/users/{carol_id}", headers=h).status_code, 404)


class DeviceTests(Base):
    def test_T11_device_key_required(self):
        self.assertEqual(self.c.post("/api/device/ingest", json=self.sample()).status_code, 401)
        self.assertEqual(self.ingest(self.sample(), key="wrong").status_code, 401)
        self.assertEqual(self.ingest(self.sample()).status_code, 200)
        # a user token is not a device key
        self.assertEqual(self.c.post("/api/device/ingest", json=self.sample(), headers=self.H(self.admin)).status_code, 401)

    def test_T12_readings_and_min_max(self):
        for v, i, t in [(10.0, 1.0, 20.0), (14.0, 2.0, 25.0), (12.0, 1.5, 22.0)]:
            self.ingest(self.sample(v=[v, 5.0], i=[i, 0.5], w=[v * i, 2.5], t=[t, 40.0]))
        s = self.c.get("/api/devices/1/summary?hours=1", headers=self.H(self.admin)).get_json()
        self.assertTrue(s["device"]["online"])
        self.assertEqual(s["samples"], 3)
        self.assertEqual(s["agg"]["v1"], {"min": 10.0, "max": 14.0})
        self.assertEqual(s["agg"]["i1"], {"min": 1.0, "max": 2.0})
        self.assertEqual(s["agg"]["w1"], {"min": 10.0, "max": 28.0})
        self.assertEqual(s["agg"]["t1"], {"min": 20.0, "max": 25.0})
        self.assertEqual(s["latest"]["v1"], 12.0)

    def test_T13_alarm_events(self):
        self.ingest(self.sample(alarms=["V1_OVER", "DOOR2"]))
        self.ingest(self.sample(alarms=["V1_OVER"]))
        self.ingest(self.sample(alarms=[]))
        ev = self.c.get("/api/devices/1/events", headers=self.H(self.admin)).get_json()
        msgs = [e["message"] for e in ev]
        self.assertIn("Voltage 1 over limit - raised", msgs)
        self.assertIn("Door sensor 2 triggered - raised", msgs)
        self.assertIn("Voltage 1 over limit - cleared", msgs)
        self.assertEqual(sum(1 for m in msgs if m == "Voltage 1 over limit - raised"), 1)   # no duplicate while active

    def test_T14_config_push(self):
        h = self.H(self.admin)
        self.ingest(self.sample(cfg={"v0uv": 4.5, "v0ov": 28, "i0oc": 3.0}))
        r = self.c.put("/api/devices/1/config", json={"v0uv": 6, "v0ov": 24}, headers=h)
        self.assertEqual(r.get_json()["version"], 1)
        resp = self.ingest(self.sample(cfg_ver=0)).get_json()           # device has an old version -> receives it
        self.assertEqual(resp["cfg_ver"], 1)
        self.assertEqual(resp["v0uv"], 6)
        self.assertEqual(resp["v0ov"], 24)
        self.assertEqual(resp["i0oc"], 3.0)                              # merged with the reported settings
        again = self.ingest(self.sample(cfg_ver=1)).get_json()          # device is current -> no settings repeated
        self.assertNotIn("v0uv", again)

    def test_T15_config_validation(self):
        h = self.H(self.admin)
        for bad in ({"v0uv": 30, "v0ov": 20}, {"nonsense": 1}, {"v0ov": 99}, {"i0oc": 0}, {"t0hi": "hot"}, {}, []):
            r = self.c.put("/api/devices/1/config", json=bad, headers=h)
            self.assertEqual(r.status_code, 400, bad)
        self.assertEqual(self.c.put("/api/devices/99/config", json={"v0uv": 5}, headers=h).status_code, 404)

    def test_T16_command_queue(self):
        h = self.H(self.admin)
        self.assertEqual(self.c.post("/api/devices/1/commands", json={"cmd": "format_disk"}, headers=h).status_code, 400)
        self.assertEqual(self.c.post("/api/devices/1/commands", json={"cmd": "reset"}, headers=h).status_code, 202)
        self.assertEqual(self.c.post("/api/devices/1/commands", json={"cmd": "clear_minmax"}, headers=h).status_code, 202)
        self.assertEqual(self.ingest(self.sample()).get_json().get("cmd"), "reset")           # oldest first
        self.assertEqual(self.ingest(self.sample()).get_json().get("cmd"), "clear_minmax")
        self.assertNotIn("cmd", self.ingest(self.sample()).get_json())                        # delivered once only

    def test_T19_history(self):
        for v in (10, 11, 12):
            self.ingest(self.sample(v=[v, 5.0]))
        h = self.H(self.admin)
        r = self.c.get("/api/devices/1/history?metric=v1&hours=1", headers=h).get_json()
        self.assertGreaterEqual(len(r["points"]), 1)
        self.assertAlmostEqual(sum(p[1] for p in r["points"]) / len(r["points"]), 11.0, places=1)
        self.assertEqual(self.c.get("/api/devices/1/history?metric=v1;DROP TABLE users", headers=h).status_code, 400)
        self.assertEqual(self.c.get("/api/devices/1/history?metric=v1&hours=abc", headers=h).status_code, 400)

    def test_T20_robust_ingest(self):
        self.assertEqual(self.c.post("/api/device/ingest", data="not json", headers={"X-Device-Key": DEVICE_KEY}).status_code, 400)
        self.assertEqual(self.ingest(self.sample(v=["x", None], t=[None, "bad"], alarms=["bad code!", 5, "V1_OVER"])).status_code, 200)
        big = self.c.post("/api/device/ingest", data=b"{" + b"x" * 20000, headers={"X-Device-Key": DEVICE_KEY, "Content-Type": "application/json"})
        self.assertEqual(big.status_code, 413)
        s = self.c.get("/api/devices/1/summary", headers=self.H(self.admin)).get_json()
        self.assertEqual(s["alarms"], ["V1_OVER"])                        # invalid alarm codes ignored

    def test_T21_device_registration(self):
        h = self.H(self.admin)
        r = self.c.post("/api/devices", json={"name": "Lab board"}, headers=h)
        self.assertEqual(r.status_code, 201)
        key = r.get_json()["api_key"]
        self.assertEqual(self.ingest(self.sample(), key=key).status_code, 200)
        devs = self.c.get("/api/devices", headers=h).get_json()
        self.assertEqual(len(devs), 2)
        self.assertEqual(self.c.post("/api/devices", json={"name": ""}, headers=h).status_code, 400)

    def test_T22_audit_trail(self):
        h = self.H(self.admin)
        self.c.post("/api/devices/1/commands", json={"cmd": "reset"}, headers=h)
        ev = self.c.get("/api/devices/1/events", headers=h).get_json()
        self.assertTrue(any(e["code"] == "AUDIT" and "reset" in e["message"] for e in ev))


if __name__ == "__main__":
    unittest.main(verbosity=2)
