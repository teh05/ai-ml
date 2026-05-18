# Nyalakan Docker Desktop lalu jalankan Flask + Grafana
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

$dockerExe = "${env:ProgramFiles}\Docker\Docker\Docker Desktop.exe"
if (-not (docker info 2>$null)) {
    if (Test-Path $dockerExe) {
        Write-Host "Menjalankan Docker Desktop..." -ForegroundColor Yellow
        Start-Process $dockerExe
        $deadline = (Get-Date).AddMinutes(3)
        do {
            Start-Sleep -Seconds 5
            docker info 2>$null | Out-Null
            if ($LASTEXITCODE -eq 0) { break }
            Write-Host "Menunggu Docker..."
        } while ((Get-Date) -lt $deadline)
    }
    if ($LASTEXITCODE -ne 0) {
        Write-Host "Docker belum siap. Buka Docker Desktop manual lalu jalankan ulang skrip ini." -ForegroundColor Red
        exit 1
    }
}

docker compose up -d --build
Write-Host ""
Write-Host "Grafana  : http://localhost:3000  (login admin / admin)" -ForegroundColor Green
Write-Host "Flask    : http://localhost:5000" -ForegroundColor Green
Write-Host "Dashboard: Menu Dashboards -> folder ESP32 -> ESP32 Water Monitor" -ForegroundColor Cyan
