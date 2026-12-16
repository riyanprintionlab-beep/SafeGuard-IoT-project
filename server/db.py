"""SQLite access layer (standard library only)."""
import os
import sqlite3
import time

from flask import current_app, g

SCHEMA = """
CREATE TABLE IF NOT EXISTS users(
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  username   TEXT NOT NULL UNIQUE COLLATE NOCASE,
  pw_hash    TEXT NOT NULL,
  role       TEXT NOT NULL CHECK(role IN ('admin','viewer')),
  created_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS devices(
  id           INTEGER PRIMARY KEY AUTOINCREMENT,
  name         TEXT NOT NULL,
  key_hash     TEXT NOT NULL UNIQUE,
  created_at   INTEGER NOT NULL,
  last_seen    INTEGER,
  last_alarms  TEXT NOT NULL DEFAULT '[]',
  reported_cfg TEXT NOT NULL DEFAULT '{}',
  desired_cfg  TEXT,
  cfg_version  INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE IF NOT EXISTS readings(
  id        INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id INTEGER NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  ts        INTEGER NOT NULL,
  v1 REAL, v2 REAL, i1 REAL, i2 REAL, w1 REAL, w2 REAL, t1 REAL, t2 REAL,
  door1 INTEGER, door2 INTEGER, door3 INTEGER, ir_mv INTEGER,
  emergency INTEGER NOT NULL DEFAULT 0,
  lockdown  INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS idx_readings_dev_ts ON readings(device_id, ts);
CREATE TABLE IF NOT EXISTS events(
  id        INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id INTEGER REFERENCES devices(id) ON DELETE CASCADE,
  ts        INTEGER NOT NULL,
  level     TEXT NOT NULL,
  code      TEXT NOT NULL,
  message   TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_events_dev_ts ON events(device_id, ts);
CREATE TABLE IF NOT EXISTS commands(
  id           INTEGER PRIMARY KEY AUTOINCREMENT,
  device_id    INTEGER NOT NULL REFERENCES devices(id) ON DELETE CASCADE,
  cmd          TEXT NOT NULL,
  created_by   TEXT NOT NULL,
  created_at   INTEGER NOT NULL,
  delivered_at INTEGER
);
"""


def now():
    return int(time.time())


def get_db():
    if "db" not in g:
        path = current_app.config["DATABASE_PATH"]
        g.db = sqlite3.connect(path, timeout=10)
        g.db.row_factory = sqlite3.Row
        g.db.execute("PRAGMA foreign_keys=ON")
    return g.db


def close_db(_exc=None):
    db = g.pop("db", None)
    if db is not None:
        db.close()


def init_db(app):
    path = app.config["DATABASE_PATH"]
    folder = os.path.dirname(path)
    if folder:
        os.makedirs(folder, exist_ok=True)
    con = sqlite3.connect(path)
    con.execute("PRAGMA journal_mode=WAL")
    con.executescript(SCHEMA)
    con.commit()
    con.close()
