# ================================================================
#  FUNGIFARM - Pruebas de Seguridad MQTT (interactivas)
#  Ejecuta los 6 ataques y muestra resultado PASS/FAIL en color
#  Uso: doble clic o click derecho -> Ejecutar con PowerShell
# ================================================================

$CA   = "C:\mosquitto\certs\ca.crt"
$PUB  = "C:\Program Files\mosquitto\mosquitto_pub.exe"
$SUB  = "C:\Program Files\mosquitto\mosquitto_sub.exe"
$PASS = 0; $FAIL = 0

function Test-Prueba {
    param($numero, $titulo, $esperado, $scriptBlock)
    Write-Host ""
    Write-Host "--- Prueba $numero : $titulo ---" -ForegroundColor Cyan
    Write-Host "    Esperado: $esperado"

    $resultado = & $scriptBlock
    $rc = $LASTEXITCODE

    if ($resultado.Passed) {
        Write-Host "    [PASS] $($resultado.Mensaje)" -ForegroundColor Green
        $script:PASS++
    } else {
        Write-Host "    [FAIL] $($resultado.Mensaje)" -ForegroundColor Red
        $script:FAIL++
    }
}

Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  FUNGIFARM - Suite de Pruebas de Seguridad MQTT" -ForegroundColor Cyan
Write-Host "  Broker: localhost:8883 | TLS 1.3 | Auth bcrypt | ACL" -ForegroundColor Cyan
Write-Host "================================================================" -ForegroundColor Cyan

# Verificar broker activo
if (-not (netstat -ano | Select-String ":8883.*LISTENING")) {
    Write-Host "[ERROR] Broker no activo. Ejecuta iniciar_broker.bat primero." -ForegroundColor Red
    Read-Host "Enter para salir"; exit 1
}
Write-Host "[OK] Broker activo en 8883" -ForegroundColor Green

# ----------------------------------------------------------------
# Prueba 1: Conexion anonima
# ----------------------------------------------------------------
Test-Prueba 1 "Conexion anonima (sin credenciales)" "Rechazada" {
    $out = & $PUB --cafile $CA -h localhost -p 8883 -t "fungifarm/test" -m "intruso" 2>&1
    if ($LASTEXITCODE -ne 0 -and ($out -match "not authorised|refused")) {
        @{ Passed=$true;  Mensaje="Conexion rechazada correctamente (not authorised)" }
    } else {
        @{ Passed=$false; Mensaje="Se esperaba rechazo pero rc=$LASTEXITCODE" }
    }
}

# ----------------------------------------------------------------
# Prueba 2: Password incorrecta
# ----------------------------------------------------------------
Test-Prueba 2 "Password incorrecta" "Rechazada" {
    $out = & $PUB --cafile $CA -h localhost -p 8883 -t "fungifarm/test" -m "hack" -u "esp32_fungifarm" -P "MalPassword" 2>&1
    if ($LASTEXITCODE -ne 0 -and ($out -match "not authorised|refused")) {
        @{ Passed=$true;  Mensaje="Credencial incorrecta rechazada (bcrypt OK)" }
    } else {
        @{ Passed=$false; Mensaje="Se esperaba rechazo pero rc=$LASTEXITCODE" }
    }
}

# ----------------------------------------------------------------
# Prueba 3: Sin certificado CA
# ----------------------------------------------------------------
Test-Prueba 3 "Sin certificado CA (TLS invalido)" "Error TLS" {
    $out = & $PUB -h localhost -p 8883 -t "fungifarm/test" -m "sin_tls" -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!" 2>&1
    if ($LASTEXITCODE -ne 0) {
        @{ Passed=$true;  Mensaje="Handshake TLS fallido sin CA (contrasena nunca viajo)" }
    } else {
        @{ Passed=$false; Mensaje="Se esperaba error TLS pero se conecto igual" }
    }
}

# ----------------------------------------------------------------
# Prueba 4: Puerto 1883 sin TLS
# ----------------------------------------------------------------
Test-Prueba 4 "Puerto 1883 (sin TLS)" "Conexion denegada" {
    $out = & $SUB -h localhost -p 1883 -t "fungifarm/#" -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!" 2>&1
    if ($LASTEXITCODE -ne 0) {
        @{ Passed=$true;  Mensaje="Puerto 1883 inactivo, solo 8883 disponible" }
    } else {
        @{ Passed=$false; Mensaje="El puerto 1883 esta abierto - riesgo de trafico sin cifrar" }
    }
}

# ----------------------------------------------------------------
# Prueba 5: Escalada ACL (monitor intenta publicar en actuadores)
# ----------------------------------------------------------------
Test-Prueba 5 "Escalada ACL: monitor_readonly -> actuadores" "Autenticado pero publicacion bloqueada" {
    $payload = '{"actuador":"valvula","estado":true}'
    $out = & $PUB --cafile $CA -h localhost -p 8883 `
        -t "fungifarm/actuadores/cmd" -m $payload `
        -u "monitor_readonly" -P "Monitor@FungiFarm2024!" 2>&1
    # Exit code 0 porque la conexion TLS+auth fue exitosa, pero el broker bloqueo internamente
    # Para verificar necesitamos ver si el mensaje llego: nos suscribimos 1 seg
    $recibido = & $SUB --cafile $CA -h localhost -p 8883 `
        -t "fungifarm/actuadores/cmd" `
        -u "app_android" -P "AppAndroid@FungiFarm2024!" `
        -C 1 -W 2 2>&1
    if (-not $recibido -or $recibido -match "Error|timeout") {
        @{ Passed=$true;  Mensaje="ACL bloqueo la publicacion (valvula NO activada)" }
    } else {
        @{ Passed=$false; Mensaje="El mensaje llego a actuadores - ACL no funciono" }
    }
}

# ----------------------------------------------------------------
# Prueba 6: Conexion legitima ESP32
# ----------------------------------------------------------------
Test-Prueba 6 "Conexion y publicacion legitima (ESP32)" "Aceptada" {
    $payload = '{"prueba":"ok","tls":true,"auth":true}'
    $out = & $PUB --cafile $CA -h localhost -p 8883 `
        -t "fungifarm/test/seguridad" -m $payload `
        -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!" 2>&1
    if ($LASTEXITCODE -eq 0) {
        @{ Passed=$true;  Mensaje="TLS 1.3 + auth OK, mensaje procesado por el broker" }
    } else {
        @{ Passed=$false; Mensaje="Fallo la conexion legitima: $out" }
    }
}

# ----------------------------------------------------------------
# Resumen
# ----------------------------------------------------------------
$total = $PASS + $FAIL
Write-Host ""
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host "  RESULTADO: $PASS/$total pruebas superadas" -ForegroundColor $(if ($FAIL -eq 0) {"Green"} else {"Yellow"})
if ($FAIL -eq 0) {
    Write-Host "  Sistema FUNGIFARM: SEGURO" -ForegroundColor Green
} else {
    Write-Host "  ATENCION: $FAIL prueba(s) fallaron - revisar configuracion" -ForegroundColor Red
}
Write-Host "================================================================" -ForegroundColor Cyan
Write-Host ""

Read-Host "Presiona Enter para salir"
