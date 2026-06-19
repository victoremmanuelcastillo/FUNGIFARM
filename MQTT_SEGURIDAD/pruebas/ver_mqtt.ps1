# ================================================================
#  FUNGIFARM - Monitor MQTT en tiempo real
#  Muestra todos los mensajes que publica el ESP32
#  Uso: doble clic o click derecho -> Ejecutar con PowerShell
# ================================================================

$CA   = "C:\mosquitto\certs\ca.crt"
$MOSQ = "C:\Program Files\mosquitto\mosquitto_sub.exe"

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  FUNGIFARM - Monitor MQTT en vivo" -ForegroundColor Cyan
Write-Host "  Broker: localhost:8883  (TLS 1.3)" -ForegroundColor Cyan
Write-Host "  Usuario: monitor_readonly (solo lectura)" -ForegroundColor Cyan
Write-Host "  Topicos: sensores / alertas / sistema" -ForegroundColor Cyan
Write-Host "  Ctrl+C para salir" -ForegroundColor Yellow
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

# Verificar que el broker esta activo
if (-not (netstat -ano | Select-String ":8883.*LISTENING")) {
    Write-Host "[ERROR] El broker no esta activo en 8883." -ForegroundColor Red
    Write-Host "        Ejecuta: iniciar_broker.bat" -ForegroundColor Yellow
    Read-Host "Presiona Enter para salir"
    exit 1
}

Write-Host "[OK] Broker activo" -ForegroundColor Green
Write-Host "[..] Esperando mensajes del ESP32..." -ForegroundColor Yellow
Write-Host ""

& $MOSQ `
    --cafile $CA `
    -h localhost -p 8883 `
    -u "monitor_readonly" -P "Monitor@FungiFarm2024!" `
    -t "fungifarm/sensores/#" `
    -t "fungifarm/alertas/#" `
    -t "fungifarm/sistema/#" `
    -v
