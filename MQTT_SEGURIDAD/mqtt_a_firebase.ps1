# ================================================================
#  FUNGIFARM - Puente MQTT -> Firebase
#  Lee datos del broker MQTT (TLS) y los sube a Firebase RTDB
#  Ejecutar con: click derecho -> Ejecutar con PowerShell
# ================================================================

$CA      = "C:\mosquitto\certs\ca.crt"
$MOSQ    = "C:\Program Files\mosquitto\mosquitto_sub.exe"
$FB_URL  = "https://fungifarm-a0674-default-rtdb.firebaseio.com"

# Credenciales Firebase REST (usa la API key publica para escritura anonima
# o con el token del usuario esp32@fungifarm.com via REST Auth)
$FB_KEY  = "AIzaSyDNTyfpEdI-fWuZWL4u7U1Cldx_ks_Dhjg"

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  FUNGIFARM - Puente MQTT -> Firebase" -ForegroundColor Cyan
Write-Host "  MQTT:     localhost:8883 (TLS 1.3)" -ForegroundColor Cyan
Write-Host "  Firebase: fungifarm-a0674-default-rtdb" -ForegroundColor Cyan
Write-Host "  Ctrl+C para detener" -ForegroundColor Yellow
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

# --- Autenticar en Firebase para obtener idToken ---
function Get-FirebaseToken {
    $body = @{
        email    = "esp32@fungifarm.com"
        password = "fungifarm2024"
        returnSecureToken = $true
    } | ConvertTo-Json

    try {
        $r = Invoke-RestMethod `
            -Uri "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=$FB_KEY" `
            -Method POST `
            -ContentType "application/json" `
            -Body $body
        return $r.idToken
    } catch {
        Write-Host "[ERROR] No se pudo autenticar en Firebase: $_" -ForegroundColor Red
        return $null
    }
}

# --- Escribir un nodo en Firebase RTDB ---
function Set-FirebaseNode {
    param($path, $data, $token)
    try {
        $json = $data | ConvertTo-Json -Compress
        Invoke-RestMethod `
            -Uri "$FB_URL/$path.json?auth=$token" `
            -Method PUT `
            -ContentType "application/json" `
            -Body $json | Out-Null
    } catch {
        Write-Host "[FB ERROR] $path : $_" -ForegroundColor Red
    }
}

# --- Obtener token (se renueva cada 55 min) ---
Write-Host "[..] Autenticando en Firebase..." -ForegroundColor Yellow
$token      = Get-FirebaseToken
$tokenTimer = [System.Diagnostics.Stopwatch]::StartNew()

if (-not $token) {
    Write-Host "[ERROR] Sin token Firebase. Verifica credenciales." -ForegroundColor Red
    Read-Host "Enter para salir"; exit 1
}
Write-Host "[OK] Firebase autenticado" -ForegroundColor Green

# Verificar broker
if (-not (netstat -ano | Select-String ":8883.*LISTENING")) {
    Write-Host "[ERROR] Broker MQTT no activo. Ejecuta iniciar_broker.bat" -ForegroundColor Red
    Read-Host "Enter para salir"; exit 1
}
Write-Host "[OK] Broker MQTT activo" -ForegroundColor Green
Write-Host ""
Write-Host "Escuchando mensajes del ESP32..." -ForegroundColor Green
Write-Host ""

# --- Lanzar mosquitto_sub como proceso y leer su stdout linea a linea ---
$psi                        = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName               = $MOSQ
$psi.Arguments              = "--cafile `"$CA`" -h localhost -p 8883 -u monitor_readonly -P `"Monitor@FungiFarm2024!`" -t `"fungifarm/sensores`" -t `"fungifarm/sistema`" -t `"fungifarm/alertas/#`" -v"
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError  = $true
$psi.UseShellExecute        = $false
$psi.CreateNoWindow         = $true

$proc = New-Object System.Diagnostics.Process
$proc.StartInfo = $psi
$proc.Start() | Out-Null

Write-Host "[OK] mosquitto_sub conectado (PID $($proc.Id))" -ForegroundColor Green
Write-Host ""

try {
    while (-not $proc.StandardOutput.EndOfStream) {

        # Renovar token cada 55 minutos
        if ($tokenTimer.Elapsed.TotalMinutes -gt 55) {
            $token = Get-FirebaseToken
            $tokenTimer.Restart()
            Write-Host "[FB] Token renovado" -ForegroundColor DarkGray
        }

        $line = $proc.StandardOutput.ReadLine()
        if (-not $line) { continue }

        # Formato de mosquitto_sub -v:  "topico payload"
        $space = $line.IndexOf(" ")
        if ($space -lt 0) { continue }

        $topic   = $line.Substring(0, $space)
        $payload = $line.Substring($space + 1)
        $ts      = Get-Date -Format "HH:mm:ss"

        # Parsear JSON del payload
        try { $data = $payload | ConvertFrom-Json } catch { continue }

        switch ($topic) {

            "fungifarm/sensores" {
                Write-Host "[$ts] SENSORES  Temp=$($data.temperatura_c)C  Hum=$($data.humedad_relativa_pct)%  CO2=$($data.co2_ppm)ppm  Sust=$($data.humedad_sustrato_pct)%" -ForegroundColor White

                # Subir a Firebase
                Set-FirebaseNode "fungifarm/sensores" @{
                    temperatura_c        = $data.temperatura_c
                    humedad_relativa_pct = $data.humedad_relativa_pct
                    co2_ppm              = $data.co2_ppm
                    humedad_sustrato_pct = $data.humedad_sustrato_pct
                    timestamp_unix       = [int][double]::Parse((Get-Date -UFormat %s))
                    ultima_actualizacion = (Get-Date -Format "yyyy-MM-dd HH:mm:ss")
                } $token
                Write-Host "       -> Firebase OK (sensores)" -ForegroundColor DarkGreen
            }

            "fungifarm/sistema" {
                Write-Host "[$ts] SISTEMA   IP=$($data.ip)  RSSI=$($data.rssi)dBm  TLS=$($data.tls_activo)  Pkts=$($data.pkts_enviados)" -ForegroundColor Cyan

                Set-FirebaseNode "fungifarm/sistema" @{
                    online               = $data.online
                    ip                   = $data.ip
                    rssi                 = $data.rssi
                    tls_activo           = $data.tls_activo
                    auth_ok              = $data.auth_ok
                    pkts_enviados        = $data.pkts_enviados
                    version              = $data.version
                    ultima_actualizacion = (Get-Date -Format "yyyy-MM-dd HH:mm:ss")
                } $token
                Write-Host "       -> Firebase OK (sistema)" -ForegroundColor DarkGreen
            }

            { $_ -like "fungifarm/alertas/*" } {
                Write-Host "[$ts] ALERTA    $topic : $payload" -ForegroundColor Yellow

                Set-FirebaseNode "fungifarm/alertas" @{
                    mensaje              = $payload
                    topic                = $topic
                    timestamp            = (Get-Date -Format "yyyy-MM-dd HH:mm:ss")
                } $token
            }
        }
    }
} finally {
    if (-not $proc.HasExited) { $proc.Kill() }
    Write-Host ""
    Write-Host "Puente detenido." -ForegroundColor Yellow
    Read-Host "Enter para salir"
}
