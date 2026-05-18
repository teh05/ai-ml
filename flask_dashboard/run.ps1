# Jalankan Flask lokal (POST /data dari ESP32)
# Jika pakai Docker: .\start-grafana.ps1 — jangan jalankan ini bersamaan (port 5000 bentrok).
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

$dockerOn5000 = docker ps --format "{{.Names}} {{.Ports}}" 2>$null | Select-String "5000"
if ($dockerOn5000) {
    Write-Host "Port 5000 dipakai Docker ($dockerOn5000)." -ForegroundColor Yellow
    Write-Host "Dashboard: http://localhost:5000  |  Grafana: http://localhost:3000" -ForegroundColor Green
    Write-Host "Hentikan Docker dulu jika ingin Flask lokal: docker compose down" -ForegroundColor Yellow
    exit 0
}

if (-not (Test-Path ".env")) {
    Copy-Item ".env.example" ".env"
    Write-Host "Created .env from .env.example" -ForegroundColor Yellow
}

python -m pip install -q -r requirements.txt
Write-Host "DB: $((Resolve-Path '..\data\sensors.db' -ErrorAction SilentlyContinue))" -ForegroundColor Cyan
python app.py
