@echo off
:: ================================================================
::  FUNGIFARM - Iniciar Broker Mosquitto Seguro
::  Doble clic para arrancar (no necesita ser administrador)
:: ================================================================

title FUNGIFARM Broker MQTT

echo.
echo ================================================================
echo   FUNGIFARM - Broker MQTT Seguro
echo   Puerto: 8883 (MQTTS con TLS 1.3)
echo   Auth: SI  ^|  ACL: SI  ^|  Puerto 1883: DESACTIVADO
echo   Ctrl+C para detener
echo ================================================================
echo.

:: Verificar si ya esta corriendo
netstat -ano | find ":8883" | find "LISTENING" >nul 2>&1
if %errorlevel%==0 (
    echo [OK] El broker ya esta corriendo en el puerto 8883
    echo.
    pause
    exit /b 0
)

:: Arrancar mosquitto con la config segura del proyecto
"C:\Program Files\mosquitto\mosquitto.exe" -c "C:\Users\Elpro\Downloads\FUNGIFARM\MQTT_SEGURIDAD\broker\mosquitto.conf" -v
