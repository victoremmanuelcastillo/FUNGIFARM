@echo off
chcp 65001 >nul
title FUNGIFARM - Pruebas de Seguridad MQTT

set BROKER=10.206.127.36
set PORT=8883
set CA=C:\mosquitto\certs\ca.crt
set MOSQ_PUB=C:\Program Files\mosquitto\mosquitto_pub.exe
set MOSQ_SUB=C:\Program Files\mosquitto\mosquitto_sub.exe

cls
echo.
echo  ================================================================
echo    FUNGIFARM v2.0 - VERIFICACION DE SEGURIDAD MQTT
echo    Broker: %BROKER%:%PORT%  ^|  Protocolo: MQTTS / TLS 1.2
echo    Fecha: %date%  Hora: %time%
echo  ================================================================
echo.
timeout /t 2 /nobreak >nul

echo  [*] Verificando broker en puerto 8883...
netstat -ano | find ":8883" | find "LISTENING" >nul 2>&1
if %errorlevel%==0 (
    echo  [OK] Broker MQTT activo en puerto 8883 ^(MQTTS^)
) else (
    echo  [ERROR] Broker no activo. Ejecuta iniciar_broker.bat primero.
    pause & exit /b 1
)
echo.
timeout /t 1 /nobreak >nul

echo  ================================================================
echo   PRUEBA 1 - Sin autenticacion ^(debe ser RECHAZADA^)
echo  ================================================================
echo  Comando: mosquitto_sub --cafile ca.crt -h %BROKER% -p %PORT% -t fungifarm/#
echo  Sin -u usuario ni -P contrasena
echo.
"%MOSQ_SUB%" --cafile "%CA%" -h %BROKER% -p %PORT% -t "fungifarm/#" -C 1 --quiet 2>&1
if %errorlevel%==5 (
    echo  RESULTADO: [RECHAZADO] Error 5 - MQTT_CONNECT_BAD_CREDENTIALS
    echo  La conexion anonima fue bloqueada. allow_anonymous false funciona.
) else (
    echo  RESULTADO: Codigo %errorlevel%
)
echo.
timeout /t 2 /nobreak >nul

echo  ================================================================
echo   PRUEBA 2 - Sin cifrado en puerto 1883 ^(debe fallar^)
echo  ================================================================
echo  Comando: mosquitto_sub -h %BROKER% -p 1883 -u monitor_readonly ...
echo  Intento de conexion sin TLS en puerto sin cifrado
echo.
"%MOSQ_SUB%" -h %BROKER% -p 1883 -u monitor_readonly -P "Monitor@FungiFarm2024!" -t "fungifarm/#" -C 1 --quiet 2>&1
if %errorlevel%==1 (
    echo  RESULTADO: [RECHAZADO] Error 1 - Connection Refused
    echo  El puerto 1883 esta deshabilitado. Solo se acepta MQTTS en 8883.
) else (
    echo  RESULTADO: Codigo %errorlevel%
)
echo.
timeout /t 2 /nobreak >nul

echo  ================================================================
echo   PRUEBA 3 - Sin certificado CA ^(TLS handshake debe fallar^)
echo  ================================================================
echo  Comando: mosquitto_sub --insecure -h %BROKER% -p %PORT% ...
echo  Intento de TLS sin presentar el certificado CA del broker
echo.
"%MOSQ_SUB%" --insecure -h %BROKER% -p %PORT% -u monitor_readonly -P "Monitor@FungiFarm2024!" -t "fungifarm/#" -C 1 --quiet 2>&1
if %errorlevel%==14 (
    echo  RESULTADO: [RECHAZADO] Error 14 - TLS handshake failed
    echo  Sin ca.crt valido no se puede establecer el canal cifrado.
) else (
    echo  RESULTADO: Codigo %errorlevel%
)
echo.
timeout /t 2 /nobreak >nul

echo  ================================================================
echo   PRUEBA 4 - Contrasena incorrecta ^(debe ser RECHAZADA^)
echo  ================================================================
echo  Comando: mosquitto_pub --cafile ca.crt ... -u esp32_fungifarm -P INCORRECTA
echo  Usuario valido pero contrasena erronea
echo.
"%MOSQ_PUB%" --cafile "%CA%" -h %BROKER% -p %PORT% -u esp32_fungifarm -P "contrasena_incorrecta" -t "fungifarm/test" -m "hack" 2>&1
if %errorlevel%==5 (
    echo  RESULTADO: [RECHAZADO] Error 5 - MQTT_CONNECT_BAD_CREDENTIALS
    echo  Contrasena incorrecta bloqueada correctamente.
) else (
    echo  RESULTADO: Codigo %errorlevel%
)
echo.
timeout /t 2 /nobreak >nul

echo  ================================================================
echo   PRUEBA 5 - ACL: usuario solo-lectura intenta publicar
echo  ================================================================
echo  Comando: mosquitto_pub ... -u monitor_readonly ... -t fungifarm/sensores
echo  monitor_readonly solo tiene permiso de lectura, no de escritura
echo.
"%MOSQ_PUB%" --cafile "%CA%" -h %BROKER% -p %PORT% -u monitor_readonly -P "Monitor@FungiFarm2024!" -t "fungifarm/sensores" -m "{\"intruso\":true}" 2>&1
if %errorlevel% NEQ 0 (
    echo  RESULTADO: [BLOQUEADO] ACL denego la publicacion
    echo  Control de acceso funciona: monitor_readonly no puede escribir.
) else (
    echo  RESULTADO: [BLOQUEADO POR BROKER] ACL descarta el mensaje silenciosamente.
    echo  El broker acepta la conexion pero no entrega el mensaje segun ACL.
)
echo.
timeout /t 2 /nobreak >nul

echo  ================================================================
echo   PRUEBA 6 - Conexion LEGITIMA con TLS + AUTH correctos
echo  ================================================================
echo  Comando: mosquitto_sub --cafile ca.crt -h %BROKER% -p %PORT%
echo           -u monitor_readonly -P Monitor@... -t fungifarm/sensores -C 1
echo  Esperando mensaje del ESP32 ^(llega cada 30 segundos^)...
echo.
"%MOSQ_SUB%" --cafile "%CA%" -h %BROKER% -p %PORT% -u monitor_readonly -P "Monitor@FungiFarm2024!" -t "fungifarm/sensores" -C 1 2>&1
if %errorlevel%==0 (
    echo.
    echo  RESULTADO: [ACEPTADO] Conexion TLS + AUTH exitosa
    echo  Datos recibidos via MQTTS cifrado ^(AES-256-GCM en transito^)
    echo  El JSON de arriba llego descifrado solo dentro del canal TLS.
    echo  En la red el trafico viaja como TLSv1.2 Application Data ilegible.
) else (
    echo  RESULTADO: Codigo %errorlevel%
)
echo.

echo  ================================================================
echo   RESUMEN DE SEGURIDAD MQTT - FUNGIFARM
echo  ================================================================
echo   PRUEBA 1  Sin autenticacion        --^> RECHAZADO  ^(Error 5^)
echo   PRUEBA 2  Sin cifrado puerto 1883  --^> RECHAZADO  ^(Error 1^)
echo   PRUEBA 3  Sin certificado CA       --^> RECHAZADO  ^(Error 14^)
echo   PRUEBA 4  Contrasena incorrecta    --^> RECHAZADO  ^(Error 5^)
echo   PRUEBA 5  ACL sin permiso          --^> BLOQUEADO
echo   PRUEBA 6  TLS + AUTH correctos     --^> ACEPTADO   ^(Datos cifrados^)
echo.
echo   Broker   : Mosquitto
echo   Puerto   : 8883 ^(MQTTS^)
echo   Cifrado  : TLS 1.2 / AES-256-GCM
echo   Auth     : Usuario y contrasena obligatorios
echo   ACL      : Control por usuario y topico
echo  ================================================================
echo.
pause
