"""Run: python test_api.py (Flask harus jalan di port 5000)."""
import os
import sys

import requests

BASE = os.environ.get("TEST_BASE_URL", "http://127.0.0.1:5000")
API_KEY = os.environ.get("API_KEY", "keyesp32")
HEADERS = {"Content-Type": "application/json", "X-API-Key": API_KEY}


def main() -> int:
    failed = 0

    r = requests.get(f"{BASE}/health", timeout=5)
    if r.status_code != 200:
        print("FAIL health:", r.status_code)
        failed += 1
    else:
        print("OK health")

    r = requests.post(
        f"{BASE}/data",
        json={"suhu": 33.1, "ph": 7.0, "tds": 200},
        headers=HEADERS,
        timeout=5,
    )
    if r.status_code != 201:
        print("FAIL POST /data:", r.status_code, r.text)
        failed += 1
    else:
        print("OK POST /data:", r.json())

    r = requests.post(
        f"{BASE}/data",
        json={"suhu": 33.0, "ph": 7.1, "tds": 201},
        headers={"Content-Type": "application/json", "X-API-Key": "wrong"},
        timeout=5,
    )
    if r.status_code != 401:
        print("FAIL API key check:", r.status_code)
        failed += 1
    else:
        print("OK API key rejected")

    r = requests.get(f"{BASE}/api/telemetry", timeout=5)
    if r.status_code != 200:
        print("FAIL /api/telemetry:", r.status_code)
        failed += 1
    else:
        print("OK telemetry:", r.json())

    r = requests.get(f"{BASE}/api/history?limit=5", timeout=5)
    if r.status_code != 200 or r.json().get("count", 0) < 1:
        print("FAIL /api/history:", r.status_code, r.text)
        failed += 1
    else:
        print("OK history count:", r.json()["count"])

    if failed:
        print(f"\n{failed} test(s) failed")
        return 1
    print("\nAll tests passed")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except requests.RequestException as e:
        print("ERROR: cannot reach Flask — start app.py first:", e)
        sys.exit(1)
