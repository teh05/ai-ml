"""SQLite storage for ESP32 sensor readings."""
from __future__ import annotations

import sqlite3
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

_PROJECT_ROOT = Path(__file__).resolve().parent.parent
_DEFAULT_DB = _PROJECT_ROOT / "data" / "sensors.db"


def get_db_path() -> Path:
    import os

    raw = os.environ.get("DATABASE_PATH", "data/sensors.db")
    path = Path(raw)
    if not path.is_absolute():
        # Relatif ke folder project ai-ml (bukan parent ../)
        path = (_PROJECT_ROOT / path).resolve()
    path.parent.mkdir(parents=True, exist_ok=True)
    return path


@contextmanager
def get_connection():
    conn = sqlite3.connect(get_db_path(), detect_types=sqlite3.PARSE_DECLTYPES)
    conn.row_factory = sqlite3.Row
    # DELETE mode: file terbaca bersama oleh Grafana container (hindari WAL di Docker Windows)
    conn.execute("PRAGMA journal_mode=DELETE")
    conn.execute("PRAGMA synchronous=FULL")
    try:
        yield conn
        conn.commit()
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()


def init_db() -> None:
    with get_connection() as conn:
        conn.execute(
            """
            CREATE TABLE IF NOT EXISTS readings (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                ts TEXT NOT NULL,
                suhu REAL NOT NULL,
                ph REAL NOT NULL,
                tds REAL NOT NULL,
                sha256 TEXT,
                aes_cbc_hex TEXT
            )
            """
        )
        conn.execute(
            "CREATE INDEX IF NOT EXISTS idx_readings_ts ON readings(ts DESC)"
        )


def insert_reading(
    suhu: float,
    ph: float,
    tds: float,
    sha256: str | None = None,
    aes_cbc_hex: str | None = None,
) -> int:
    ts = datetime.now(timezone.utc).isoformat()
    with get_connection() as conn:
        cur = conn.execute(
            """
            INSERT INTO readings (ts, suhu, ph, tds, sha256, aes_cbc_hex)
            VALUES (?, ?, ?, ?, ?, ?)
            """,
            (ts, suhu, ph, tds, sha256, aes_cbc_hex),
        )
        return int(cur.lastrowid)


def get_latest() -> dict[str, Any] | None:
    with get_connection() as conn:
        row = conn.execute(
            """
            SELECT id, ts, suhu, ph, tds, sha256, aes_cbc_hex
            FROM readings
            ORDER BY id DESC
            LIMIT 1
            """
        ).fetchone()
    return dict(row) if row else None


def get_history(limit: int = 100) -> list[dict[str, Any]]:
    limit = max(1, min(limit, 1000))
    with get_connection() as conn:
        rows = conn.execute(
            """
            SELECT id, ts, suhu, ph, tds, sha256, aes_cbc_hex
            FROM readings
            ORDER BY id DESC
            LIMIT ?
            """,
            (limit,),
        ).fetchall()
    return [dict(r) for r in rows]
