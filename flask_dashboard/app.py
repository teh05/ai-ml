"""
ESP32 IoT backend: POST /data (push from ESP32) -> SQLite.
Dashboard & Grafana read from database.
"""
from __future__ import annotations

import os
from pathlib import Path

from dotenv import load_dotenv
from flask import Flask, jsonify, render_template, request

from db import get_db_path, get_history, get_latest, init_db, insert_reading

_ENV_FILE = Path(__file__).resolve().parent / ".env"
load_dotenv(_ENV_FILE, override=True)

app = Flask(__name__)
init_db()


def _log_db_status() -> None:
    import sqlite3

    path = get_db_path()
    try:
        count = sqlite3.connect(path).execute("SELECT COUNT(*) FROM readings").fetchone()[0]
    except sqlite3.Error:
        count = "?"
    print(f"SQLite: {path} ({count} baris)")


_log_db_status()


def _api_key() -> str:
    return os.environ.get("API_KEY", "keyesp32")


def _check_api_key() -> bool:
    return request.headers.get("X-API-Key") == _api_key()


def _parse_sensor_body(data: dict) -> tuple[float, float, float, str | None, str | None]:
    try:
        suhu = float(data["suhu"])
        ph = float(data["ph"])
        tds = float(data["tds"])
    except (KeyError, TypeError, ValueError) as e:
        raise ValueError("suhu, ph, tds required as numbers") from e

    if not (-40 <= suhu <= 125):
        raise ValueError("suhu out of range")
    if not (0 <= ph <= 14):
        raise ValueError("ph out of range")
    if tds < 0:
        raise ValueError("tds must be >= 0")

    sha = data.get("sha256")
    aes = data.get("aes_cbc_hex")
    return suhu, ph, tds, str(sha) if sha else None, str(aes) if aes else None


@app.route("/data", methods=["POST"])
def ingest_data():
    """ESP32 POST JSON + header X-API-Key."""
    if not _check_api_key():
        return jsonify({"ok": False, "error": "invalid API key"}), 401

    data = request.get_json(silent=True)
    if not isinstance(data, dict):
        return jsonify({"ok": False, "error": "JSON body required"}), 400

    try:
        suhu, ph, tds, sha, aes = _parse_sensor_body(data)
    except ValueError as e:
        return jsonify({"ok": False, "error": str(e)}), 400

    row_id = insert_reading(suhu, ph, tds, sha, aes)
    latest = get_latest()
    return jsonify(
        {
            "ok": True,
            "id": row_id,
            "message": "saved",
            "ts": latest["ts"] if latest else None,
        }
    ), 201


@app.route("/")
def index():
    latest = get_latest()
    payload = None
    if latest:
        payload = {
            "suhu": latest["suhu"],
            "ph": latest["ph"],
            "tds": latest["tds"],
            "sha256": latest.get("sha256"),
            "aes_cbc_hex": latest.get("aes_cbc_hex"),
            "ts": latest.get("ts"),
            "id": latest.get("id"),
        }
    return render_template(
        "index.html",
        data=payload,
        error=None if payload else "Belum ada data. Pastikan ESP32 POST ke /data.",
        source="SQLite (POST dari ESP32)",
    )


@app.route("/api/telemetry")
def api_telemetry():
    latest = get_latest()
    if not latest:
        return jsonify({"ok": False, "error": "no readings yet"}), 404
    return jsonify(
        {
            "ok": True,
            "suhu": latest["suhu"],
            "ph": latest["ph"],
            "tds": latest["tds"],
            "sha256": latest.get("sha256"),
            "aes_cbc_hex": latest.get("aes_cbc_hex"),
            "ts": latest.get("ts"),
            "id": latest.get("id"),
        }
    )


@app.route("/api/history")
def api_history():
    limit = request.args.get("limit", 100, type=int)
    rows = get_history(limit)
    return jsonify({"ok": True, "count": len(rows), "readings": rows})


@app.route("/api/history/grafana")
def api_history_grafana():
    """Array JSON untuk Grafana Infinity (urutan waktu naik)."""
    limit = request.args.get("limit", 500, type=int)
    rows = get_history(limit)
    rows.reverse()
    return jsonify(rows)


@app.route("/health")
def health():
    return jsonify({"ok": True, "service": "esp32-iot-flask"})


if __name__ == "__main__":
    init_db()
    host = os.environ.get("FLASK_HOST", "0.0.0.0")
    port = int(os.environ.get("FLASK_PORT", "5000"))
    debug = os.environ.get("FLASK_DEBUG", "0") == "1"
    app.run(host=host, port=port, debug=debug)
