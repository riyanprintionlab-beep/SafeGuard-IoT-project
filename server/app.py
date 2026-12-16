"""SafeGuard IoT cloud server: REST API + dashboard for ESP32-S2 devices."""
import json
import os
import re
import secrets
import time

from flask import Flask, g, jsonify, request, send_from_directory

import auth
import db
from auth import err, login_required

ALARM_TEXT = {
    "EMERGENCY": "Emergency active", "LOCKDOWN": "Lockdown active", "FIRE": "Fire detected",
    "DOOR1": "Door sensor 1 triggered", "DOOR2": "Door sensor 2 triggered", "DOOR3": "Door sensor 3 triggered",
}
for _k in (1, 2):
    ALARM_TEXT[f"V{_k}_UNDER"] = f"Voltage {_k} under limit"
    ALARM_TEXT[f"V{_k}_OVER"] = f"Voltage {_k} over limit"
    ALARM_TEXT[f"I{_k}_OC"] = f"Overcurrent on current input {_k}"
    ALARM_TEXT[f"T{_k}_HOT"] = f"Temperature {_k} above limit"
    ALARM_TEXT[f"T{_k}_SENSOR"] = f"Temperature sensor {_k} open/shorted"

COMMANDS = ("reset", "emergency", "clear_minmax")
METRICS = ("v1", "v2", "i1", "i2", "w1", "w2", "t1", "t2")
ONLINE_SECONDS = 30
USERNAME_RE = re.compile(r"^[A-Za-z0-9_.-]{3,32}$")
CODE_RE = re.compile(r"^[A-Z0-9_]{1,32}$")
_last_purge = {"t": 0}


def create_app(test_config=None):
    app = Flask(__name__, static_folder="static")
    app.config.update(
        SECRET_KEY=os.environ.get("SECRET_KEY", ""),
        DATABASE_PATH=os.environ.get("DATABASE_PATH", os.path.join("data", "safeguard.db")),
        RETENTION_DAYS=int(os.environ.get("RETENTION_DAYS", "30")),
        MAX_CONTENT_LENGTH=16 * 1024,
    )
    if test_config:
        app.config.update(test_config)
    if not app.config["SECRET_KEY"]:
        app.config["SECRET_KEY"] = secrets.token_hex(32)
        print("WARNING: SECRET_KEY not set - using a random key (logins reset on restart)")

    db.init_db(app)
    app.teardown_appcontext(db.close_db)
    with app.app_context():
        seed(app)

    @app.after_request
    def headers(resp):
        resp.headers["X-Content-Type-Options"] = "nosniff"
        resp.headers["X-Frame-Options"] = "DENY"
        if request.path.startswith("/api/"):
            resp.headers["Cache-Control"] = "no-store"
        return resp

    register_routes(app)
    return app


def seed(app):
    con = db.get_db()
    if con.execute("SELECT COUNT(*) FROM users").fetchone()[0] == 0:
        pw = os.environ.get("ADMIN_PASSWORD") or secrets.token_urlsafe(9)
        con.execute("INSERT INTO users(username,pw_hash,role,created_at) VALUES(?,?,?,?)",
                    ("admin", auth.hash_password(pw), "admin", db.now()))
        if not os.environ.get("ADMIN_PASSWORD"):
            print(f"FIRST START: created user 'admin' with password: {pw}")
    key = os.environ.get("SEED_DEVICE_KEY")
    if key and not con.execute("SELECT 1 FROM devices WHERE key_hash=?", (auth.hash_key(key),)).fetchone():
        con.execute("INSERT INTO devices(name,key_hash,created_at) VALUES(?,?,?)",
                    ("SafeGuard-1", auth.hash_key(key), db.now()))
    con.commit()


def num(x):
    """number or None (JSON null / garbage)"""
    if isinstance(x, bool) or x is None:
        return None
    try:
        f = float(x)
    except (TypeError, ValueError):
        return None
    return f if f == f and abs(f) < 1e9 else None


def pick(lst, i):
    return num(lst[i]) if isinstance(lst, list) and i < len(lst) else None


def log_event(con, device_id, level, code, message, ts=None):
    con.execute("INSERT INTO events(device_id,ts,level,code,message) VALUES(?,?,?,?,?)",
                (device_id, ts or db.now(), level, code, message))


# ------------------------------------------------------------- config validation
def cfg_rules():
    rules = {}
    for k in (0, 1):
        rules.update({f"v{k}en": (0, 1, True), f"v{k}uv": (0, 32, False), f"v{k}ov": (0, 32, False),
                      f"i{k}en": (0, 1, True), f"i{k}oc": (0.05, 5, False), f"w{k}lim": (0, 1000, False),
                      f"t{k}en": (0, 1, True), f"t{k}hi": (-40, 150, False)})
    for k in (0, 1, 2):
        rules.update({f"d{k}en": (0, 1, True), f"d{k}trip": (5, 1500, True)})
    rules["ir"] = (5, 3000, True)
    return rules


CFG_RULES = cfg_rules()


def validate_cfg(new, base):
    """Merge `new` over `base`; return (config, error)."""
    if not isinstance(new, dict) or not new:
        return None, "config must be a non-empty object"
    cfg = dict(base)
    for key, val in new.items():
        if key not in CFG_RULES:
            return None, f"unknown setting '{key}'"
        lo, hi, is_int = CFG_RULES[key]
        v = num(val)
        if v is None or v < lo or v > hi:
            return None, f"'{key}' must be between {lo} and {hi}"
        cfg[key] = int(v) if is_int else round(v, 3)
    for k in (0, 1):
        uv, ov = cfg.get(f"v{k}uv"), cfg.get(f"v{k}ov")
        if uv is not None and ov is not None and uv >= ov:
            return None, f"v{k}: under-voltage must be lower than over-voltage"
    return cfg, None


def get_device(con, dev_id):
    return con.execute("SELECT * FROM devices WHERE id=?", (dev_id,)).fetchone()


def purge_old(con):
    t = db.now()
    if t - _last_purge["t"] < 3600:
        return
    _last_purge["t"] = t
    cutoff = t - int(os.environ.get("RETENTION_DAYS", "30")) * 86400
    con.execute("DELETE FROM readings WHERE ts<?", (cutoff,))
    con.execute("DELETE FROM events WHERE ts<?", (cutoff,))


def register_routes(app):
    # ------------------------------------------------------------ pages
    @app.get("/")
    def index():
        return send_from_directory(app.static_folder, "index.html")

    @app.get("/health")
    def health():
        db.get_db().execute("SELECT 1").fetchone()
        return jsonify({"status": "ok", "time": db.now()})

    # ------------------------------------------------------------ auth
    @app.post("/api/auth/login")
    def login():
        ip = request.headers.get("X-Forwarded-For", request.remote_addr or "?").split(",")[0].strip()
        if auth.throttled(ip):
            return err("too many failed logins, try again in a few minutes", 429)
        d = request.get_json(silent=True) or {}
        u, p = str(d.get("username", "")), str(d.get("password", ""))
        row = db.get_db().execute("SELECT * FROM users WHERE username=?", (u,)).fetchone()
        if row is None or not auth.verify_password(row["pw_hash"], p):
            auth.record_fail(ip)
            return err("wrong username or password", 401)
        auth.clear_fails(ip)
        return jsonify({"token": auth.make_token(row), "role": row["role"], "username": row["username"]})

    @app.get("/api/auth/me")
    @login_required()
    def me():
        return jsonify({"username": g.user["username"], "role": g.user["role"]})

    @app.post("/api/auth/password")
    @login_required()
    def change_password():
        d = request.get_json(silent=True) or {}
        con = db.get_db()
        row = con.execute("SELECT * FROM users WHERE id=?", (g.user["id"],)).fetchone()
        if not auth.verify_password(row["pw_hash"], str(d.get("old", ""))):
            return err("current password is wrong", 403)
        new = str(d.get("new", ""))
        if len(new) < 8:
            return err("new password must have at least 8 characters")
        con.execute("UPDATE users SET pw_hash=? WHERE id=?", (auth.hash_password(new), row["id"]))
        con.commit()
        return jsonify({"ok": True})

    # ------------------------------------------------------------ users (admin)
    @app.get("/api/users")
    @login_required("admin")
    def list_users():
        rows = db.get_db().execute("SELECT id,username,role,created_at FROM users ORDER BY id").fetchall()
        return jsonify([dict(r) for r in rows])

    @app.post("/api/users")
    @login_required("admin")
    def create_user():
        d = request.get_json(silent=True) or {}
        u, p, role = str(d.get("username", "")), str(d.get("password", "")), d.get("role", "viewer")
        if not USERNAME_RE.match(u):
            return err("username: 3-32 characters (letters, digits, _ . -)")
        if len(p) < 8:
            return err("password must have at least 8 characters")
        if role not in auth.ROLES:
            return err("role must be 'viewer' or 'admin'")
        con = db.get_db()
        try:
            con.execute("INSERT INTO users(username,pw_hash,role,created_at) VALUES(?,?,?,?)",
                        (u, auth.hash_password(p), role, db.now()))
        except Exception:
            return err("username already exists", 409)
        log_event(con, None, "info", "AUDIT", f"{g.user['username']} created user {u} ({role})")
        con.commit()
        return jsonify({"ok": True}), 201

    @app.delete("/api/users/<int:uid>")
    @login_required("admin")
    def delete_user(uid):
        con = db.get_db()
        row = con.execute("SELECT * FROM users WHERE id=?", (uid,)).fetchone()
        if row is None:
            return err("no such user", 404)
        if row["id"] == g.user["id"]:
            return err("you cannot delete your own account", 400)
        con.execute("DELETE FROM users WHERE id=?", (uid,))
        log_event(con, None, "info", "AUDIT", f"{g.user['username']} deleted user {row['username']}")
        con.commit()
        return jsonify({"ok": True})

    # ------------------------------------------------------------ devices
    @app.get("/api/devices")
    @login_required()
    def list_devices():
        rows = db.get_db().execute("SELECT id,name,last_seen,created_at FROM devices ORDER BY id").fetchall()
        t = db.now()
        return jsonify([{**dict(r), "online": bool(r["last_seen"] and t - r["last_seen"] <= ONLINE_SECONDS)}
                        for r in rows])

    @app.post("/api/devices")
    @login_required("admin")
    def create_device():
        d = request.get_json(silent=True) or {}
        name = str(d.get("name", "")).strip()
        if not 1 <= len(name) <= 40:
            return err("name: 1-40 characters")
        key = secrets.token_urlsafe(24)
        con = db.get_db()
        cur = con.execute("INSERT INTO devices(name,key_hash,created_at) VALUES(?,?,?)",
                          (name, auth.hash_key(key), db.now()))
        log_event(con, cur.lastrowid, "info", "AUDIT", f"{g.user['username']} registered device {name}")
        con.commit()
        return jsonify({"id": cur.lastrowid, "name": name, "api_key": key,
                        "note": "store this key now - it is not shown again"}), 201

    @app.delete("/api/devices/<int:dev_id>")
    @login_required("admin")
    def delete_device(dev_id):
        con = db.get_db()
        if get_device(con, dev_id) is None:
            return err("no such device", 404)
        con.execute("DELETE FROM devices WHERE id=?", (dev_id,))
        con.commit()
        return jsonify({"ok": True})

    # ------------------------------------------------------------ device ingest (device key auth)
    @app.post("/api/device/ingest")
    def ingest():
        dev = auth.device_from_key()
        if dev is None:
            return err("invalid device key", 401)
        d = request.get_json(silent=True)
        if not isinstance(d, dict):
            return err("body must be a JSON object")
        con = db.get_db()
        ts = db.now()
        doors = d.get("d") if isinstance(d.get("d"), list) else []

        def flag(i):
            return int(bool(doors[i])) if i < len(doors) else None

        ir = num(d.get("ir"))
        con.execute(
            "INSERT INTO readings(device_id,ts,v1,v2,i1,i2,w1,w2,t1,t2,door1,door2,door3,ir_mv,emergency,lockdown)"
            " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
            (dev["id"], ts, pick(d.get("v"), 0), pick(d.get("v"), 1), pick(d.get("i"), 0), pick(d.get("i"), 1),
             pick(d.get("w"), 0), pick(d.get("w"), 1), pick(d.get("t"), 0), pick(d.get("t"), 1),
             flag(0), flag(1), flag(2), int(ir) if ir is not None else None,
             int(num(d.get("emg")) or 0), int(bool(d.get("lock")))))

        # alarm transitions -> events
        raw = d.get("alarms") if isinstance(d.get("alarms"), list) else []
        new = {a for a in raw[:32] if isinstance(a, str) and CODE_RE.match(a)}
        old = set(json.loads(dev["last_alarms"]))
        for a in sorted(new - old):
            log_event(con, dev["id"], "alarm", a, ALARM_TEXT.get(a, a) + " - raised", ts)
        for a in sorted(old - new):
            log_event(con, dev["id"], "info", a, ALARM_TEXT.get(a, a) + " - cleared", ts)

        reported = {k: v for k, v in (d.get("cfg") or {}).items() if k in CFG_RULES and num(v) is not None} \
            if isinstance(d.get("cfg"), dict) else json.loads(dev["reported_cfg"])
        con.execute("UPDATE devices SET last_seen=?, last_alarms=?, reported_cfg=? WHERE id=?",
                    (ts, json.dumps(sorted(new)), json.dumps(reported), dev["id"]))

        resp = {"ok": 1, "cfg_ver": dev["cfg_version"]}
        device_ver = int(num(d.get("cfg_ver")) or 0)
        if dev["desired_cfg"] and dev["cfg_version"] > device_ver:
            resp.update(json.loads(dev["desired_cfg"]))
        cmd = con.execute("SELECT id,cmd FROM commands WHERE device_id=? AND delivered_at IS NULL "
                          "ORDER BY id LIMIT 1", (dev["id"],)).fetchone()
        if cmd:
            resp["cmd"] = cmd["cmd"]
            con.execute("UPDATE commands SET delivered_at=? WHERE id=?", (ts, cmd["id"]))
            log_event(con, dev["id"], "info", "COMMAND", f"command '{cmd['cmd']}' delivered to device", ts)
        purge_old(con)
        con.commit()
        return jsonify(resp)

    # ------------------------------------------------------------ dashboard data (viewer+)
    @app.get("/api/devices/<int:dev_id>/summary")
    @login_required()
    def summary(dev_id):
        con = db.get_db()
        dev = get_device(con, dev_id)
        if dev is None:
            return err("no such device", 404)
        try:
            hours = min(max(int(request.args.get("hours", 24)), 1), 24 * 30)
        except ValueError:
            return err("hours must be a number")
        since = db.now() - hours * 3600
        latest = con.execute("SELECT * FROM readings WHERE device_id=? ORDER BY ts DESC LIMIT 1", (dev_id,)).fetchone()
        cols = ",".join(f"MIN({m}) AS {m}_min, MAX({m}) AS {m}_max" for m in METRICS)
        agg = con.execute(f"SELECT {cols}, COUNT(*) AS n FROM readings WHERE device_id=? AND ts>=?",
                          (dev_id, since)).fetchone()
        aggd = {m: {"min": agg[f"{m}_min"], "max": agg[f"{m}_max"]} for m in METRICS}
        t = db.now()
        return jsonify({
            "device": {"id": dev["id"], "name": dev["name"], "last_seen": dev["last_seen"],
                       "online": bool(dev["last_seen"] and t - dev["last_seen"] <= ONLINE_SECONDS)},
            "latest": dict(latest) if latest else None,
            "window_hours": hours, "samples": agg["n"], "agg": aggd,
            "alarms": json.loads(dev["last_alarms"]),
            "cfg": {"reported": json.loads(dev["reported_cfg"]),
                    "desired": json.loads(dev["desired_cfg"]) if dev["desired_cfg"] else None,
                    "version": dev["cfg_version"]},
        })

    @app.get("/api/devices/<int:dev_id>/history")
    @login_required()
    def history(dev_id):
        metric = request.args.get("metric", "v1")
        if metric not in METRICS:
            return err("unknown metric")
        try:
            hours = min(max(float(request.args.get("hours", 1)), 0.05), 24 * 30)
        except ValueError:
            return err("hours must be a number")
        since = db.now() - int(hours * 3600)
        bucket = max(1, int(hours * 3600 // 400))
        rows = db.get_db().execute(
            f"SELECT (ts/?)*? AS b, AVG({metric}) AS val FROM readings "
            "WHERE device_id=? AND ts>=? AND " + metric + " IS NOT NULL GROUP BY b ORDER BY b",
            (bucket, bucket, dev_id, since)).fetchall()
        return jsonify({"metric": metric, "hours": hours, "points": [[r["b"], round(r["val"], 4)] for r in rows]})

    @app.get("/api/devices/<int:dev_id>/events")
    @login_required()
    def events(dev_id):
        try:
            limit = min(max(int(request.args.get("limit", 50)), 1), 500)
        except ValueError:
            return err("limit must be a number")
        rows = db.get_db().execute(
            "SELECT ts,level,code,message FROM events WHERE device_id=? OR device_id IS NULL "
            "ORDER BY ts DESC, id DESC LIMIT ?", (dev_id, limit)).fetchall()
        return jsonify([dict(r) for r in rows])

    # ------------------------------------------------------------ control (admin only)
    @app.put("/api/devices/<int:dev_id>/config")
    @login_required("admin")
    def put_config(dev_id):
        con = db.get_db()
        dev = get_device(con, dev_id)
        if dev is None:
            return err("no such device", 404)
        base = json.loads(dev["desired_cfg"]) if dev["desired_cfg"] else json.loads(dev["reported_cfg"])
        cfg, e = validate_cfg(request.get_json(silent=True), base)
        if e:
            return err(e)
        ver = dev["cfg_version"] + 1
        con.execute("UPDATE devices SET desired_cfg=?, cfg_version=? WHERE id=?", (json.dumps(cfg), ver, dev_id))
        log_event(con, dev_id, "info", "AUDIT", f"{g.user['username']} changed limits (config v{ver})")
        con.commit()
        return jsonify({"ok": True, "version": ver})

    @app.post("/api/devices/<int:dev_id>/commands")
    @login_required("admin")
    def post_command(dev_id):
        con = db.get_db()
        if get_device(con, dev_id) is None:
            return err("no such device", 404)
        cmd = (request.get_json(silent=True) or {}).get("cmd")
        if cmd not in COMMANDS:
            return err("cmd must be one of: " + ", ".join(COMMANDS))
        con.execute("INSERT INTO commands(device_id,cmd,created_by,created_at) VALUES(?,?,?,?)",
                    (dev_id, cmd, g.user["username"], db.now()))
        log_event(con, dev_id, "info", "AUDIT", f"{g.user['username']} queued command '{cmd}'")
        con.commit()
        return jsonify({"ok": True}), 202


app = None
if __name__ == "__main__":
    app = create_app()
    app.run(host="0.0.0.0", port=int(os.environ.get("PORT", 5000)))
