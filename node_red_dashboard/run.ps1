# Jalankan dari folder node_red_dashboard: .\run.ps1
# Set ESP32_BASE_URL ke IP ESP32 (Serial Monitor: WiFi.localIP).

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not $env:ESP32_BASE_URL) {
    $env:ESP32_BASE_URL = "http://192.168.1.100"
    Write-Host "Default ESP32_BASE_URL=$($env:ESP32_BASE_URL) - set sebelum run: `$env:ESP32_BASE_URL='http://IP_ESP32'" -ForegroundColor Yellow
}
if (-not $env:WEB_USER) { $env:WEB_USER = "admin" }
if (-not $env:WEB_PASS) { $env:WEB_PASS = "iotsecure123" }
if (-not $env:TELEMETRY_PATH) { $env:TELEMETRY_PATH = "/telemetry" }
if (-not $env:PORT) { $env:PORT = "1880" }

if (-not (Test-Path ".\node_modules\node-red\package.json")) {
    npm install
}

Write-Host ('Editor Node-RED: http://127.0.0.1:{0}/' -f $env:PORT) -ForegroundColor Cyan
Write-Host ('Dashboard UI:   http://127.0.0.1:{0}/ui' -f $env:PORT) -ForegroundColor Green
npm run start
