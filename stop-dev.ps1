# Hentikan layanan dev proyek ai-ml: Node-RED (port 1880, 1890–1892) dan Flask (5000).
# Jalankan dari folder ai-ml:  .\stop-dev.ps1

$ErrorActionPreference = "SilentlyContinue"
$ports = @(1880, 1881, 1890, 1891, 1892, 5000, 3000)
foreach ($port in $ports) {
    $conns = Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue
    foreach ($c in $conns) {
        $id = $c.OwningProcess
        if ($id -gt 0) {
            Write-Host "Stop port $port PID $id"
            Stop-Process -Id $id -Force -ErrorAction SilentlyContinue
        }
    }
}

Get-CimInstance Win32_Process |
    Where-Object {
        $_.CommandLine -and (
            $_.CommandLine -like "*node_red_dashboard*" -or
            $_.CommandLine -like "*flask_dashboard*app.py*" -or
            $_.CommandLine -like "*flask_dashboard*run.ps1*" -or
            ($_.Name -eq "python.exe" -and $_.CommandLine -like "*app.py*" -and $_.CommandLine -like "*flask_dashboard*") -or
            ($_.Name -eq "node.exe" -and $_.CommandLine -like "*node-red*red.js*")
        )
    } |
    ForEach-Object {
        Write-Host "Stop $($_.Name) PID $($_.ProcessId)"
        Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
    }

Start-Sleep -Seconds 1
Write-Host "`nListen tersisa (harus kosong untuk port proyek):"
Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue |
    Where-Object { $_.LocalPort -in $ports } |
    Select-Object LocalPort, OwningProcess |
    Format-Table -AutoSize

Write-Host "Selesai."
