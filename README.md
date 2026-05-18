# ESP32 Water Monitor (wifi-mamat → Flask → SQLite → Grafana)

## Arsitektur

```
ESP32 --POST /data--> Flask (PC :5000) --> SQLite (data/sensors.db)
                                              └── Grafana (:3000)
```

## 1. Flask lokal (tanpa Docker)

```powershell
cd flask_dashboard
.\run.ps1
```

Uji API:

```powershell
python test_api.py
```

Dashboard: http://localhost:5000

## 2. ESP32

1. Edit `ai-ml.ino`: `serverName` = `http://<IP_PC>:5000/data` (IP dari `ipconfig` di WiFi **wifi-mamat**).
2. Upload sketch. Serial 115200 — harus ada `Server Response Code: 201`.

## 3. Docker (Flask + Grafana)

```powershell
# Nyalakan Docker Desktop dulu, lalu:
.\start-grafana.ps1
# atau:
docker compose up -d --build
```

| Service | URL |
|---------|-----|
| Flask | http://localhost:5000 |
| Grafana | http://localhost:3000 (login **admin** / **admin**) |

**Buka grafik:** Menu ☰ → **Dashboards** → folder **ESP32** → **ESP32 Water Monitor**

Jika grafik kosong: pastikan ESP32 POST sukses (201) dan rentang waktu Grafana = **Last 24 hours**.

## Konfigurasi

| Item | Nilai default |
|------|----------------|
| WiFi | `wifi-mamat` |
| API Key | `keyesp32` (header `X-API-Key`) |
| DB | `data/sensors.db` |
