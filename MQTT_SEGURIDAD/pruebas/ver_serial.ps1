# ================================================================
#  FUNGIFARM - Monitor Serial del ESP32
#  Ve los logs del ESP32 en tiempo real (igual que Serial Monitor)
#  Uso: doble clic o click derecho -> Ejecutar con PowerShell
# ================================================================

$PORT     = "COM6"
$BAUDRATE = 115200

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  FUNGIFARM - Monitor Serial ESP32 ($PORT @ $BAUDRATE baud)" -ForegroundColor Cyan
Write-Host "  Ctrl+C para salir" -ForegroundColor Yellow
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

try {
    $serial = New-Object System.IO.Ports.SerialPort $PORT, $BAUDRATE, "None", 8, "One"
    $serial.Open()
    Write-Host "[OK] Puerto $PORT abierto" -ForegroundColor Green
    Write-Host ""

    while ($true) {
        $line = $serial.ReadLine()
        $ts   = Get-Date -Format "HH:mm:ss"

        # Color segun contenido
        if ($line -match "SEGURO|TLS OK|AUTH OK|PUBLICADO") {
            Write-Host "[$ts] $line" -ForegroundColor Green
        } elseif ($line -match "ERROR|FALLO|retry|Reconectando") {
            Write-Host "[$ts] $line" -ForegroundColor Red
        } elseif ($line -match "WiFi|IP:|Conectando") {
            Write-Host "[$ts] $line" -ForegroundColor Yellow
        } else {
            Write-Host "[$ts] $line" -ForegroundColor White
        }
    }
} catch {
    Write-Host "[ERROR] No se pudo abrir $PORT : $_" -ForegroundColor Red
    Write-Host "Verifica que el ESP32 este conectado por USB" -ForegroundColor Yellow
} finally {
    if ($serial -and $serial.IsOpen) { $serial.Close() }
}

Read-Host "Presiona Enter para salir"
