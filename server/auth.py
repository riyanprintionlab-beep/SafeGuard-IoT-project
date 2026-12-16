"""Authentication (JWT bearer tokens), role based authorization, login throttling."""
import hashlib
import hmac
import time
from functools import wraps

import jwt
from flask import current_app, g, jsonify, request
from werkzeug.security import check_password_hash, generate_password_hash

from db import get_db

ROLES = ("viewer", "admin")        # admin includes every viewer permission
TOKEN_HOURS = 8
_FAILS = {}                        # ip -> [timestamps of failed logins]
MAX_FAILS, WINDOW = 5, 300         # 5 failures per 5 minutes


def err(msg, code=400):
    return jsonify({"error": msg}), code


def hash_password(pw):
    return generate_password_hash(pw, method="pbkdf2:sha256")


def verify_password(pw_hash, pw):
    return check_password_hash(pw_hash, pw)


def hash_key(key):
    return hashlib.sha256(key.encode()).hexdigest()


def make_token(user):
    payload = {"sub": user["username"], "role": user["role"], "uid": user["id"],
               "exp": int(time.time()) + TOKEN_HOURS * 3600}
    return jwt.encode(payload, current_app.config["SECRET_KEY"], algorithm="HS256")


def throttled(ip):
    t = time.time()
    _FAILS[ip] = [x for x in _FAILS.get(ip, []) if t - x < WINDOW]
    return len(_FAILS[ip]) >= MAX_FAILS


def record_fail(ip):
    _FAILS.setdefault(ip, []).append(time.time())


def clear_fails(ip):
    _FAILS.pop(ip, None)


def login_required(role="viewer"):
    """Decorator: valid token required; role='admin' restricts to administrators."""
    def deco(fn):
        @wraps(fn)
        def wrapper(*a, **kw):
            header = request.headers.get("Authorization", "")
            if not header.startswith("Bearer "):
                return err("authentication required", 401)
            try:
                data = jwt.decode(header[7:], current_app.config["SECRET_KEY"], algorithms=["HS256"])
            except jwt.PyJWTError:
                return err("invalid or expired token", 401)
            row = get_db().execute("SELECT id, username, role FROM users WHERE id=?", (data["uid"],)).fetchone()
            if row is None:
                return err("user no longer exists", 401)
            if role == "admin" and row["role"] != "admin":
                return err("administrator role required", 403)
            g.user = row
            return fn(*a, **kw)
        return wrapper
    return deco


def device_from_key():
    key = request.headers.get("X-Device-Key", "")
    if not key:
        return None
    digest = hash_key(key)
    row = get_db().execute("SELECT * FROM devices WHERE key_hash=?", (digest,)).fetchone()
    if row and hmac.compare_digest(row["key_hash"], digest):
        return row
    return None
