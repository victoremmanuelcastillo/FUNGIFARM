@echo off
:: ================================================================
::  FUNGIFARM - Creacion de Usuarios en el Broker Mosquitto
::  Ejecutar DESPUES de instalar Mosquitto y generate_certs.bat
:: ================================================================

echo =====================================================
echo  FUNGIFARM - Configuracion de Usuarios MQTT
echo =====================================================

:: Verificar que mosquitto_passwd existe
where mosquitto_passwd >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] mosquitto_passwd no encontrado.
    echo Instala Mosquitto desde: https://mosquitto.org/download/
    echo y agrega C:\Program Files\mosquitto al PATH
    pause
    exit /b 1
)

if not exist "C:\mosquitto\config" mkdir "C:\mosquitto\config"

set PASSWD_FILE=C:\mosquitto\config\passwd

echo.
echo [1/3] Creando usuario ESP32 (dispositivo sensor)...
mosquitto_passwd -c -b "%PASSWD_FILE%" esp32_fungifarm Esp32@FungiFarm2024!
echo [OK] Usuario: esp32_fungifarm

echo.
echo [2/3] Creando usuario App Android (control)...
mosquitto_passwd -b "%PASSWD_FILE%" app_android App@FungiFarm2024!
echo [OK] Usuario: app_android

echo.
echo [3/3] Creando usuario Monitor (solo lectura)...
mosquitto_passwd -b "%PASSWD_FILE%" monitor_readonly Monitor@FungiFarm2024!
echo [OK] Usuario: monitor_readonly

:: Copiar ACL y configuracion
echo.
echo Copiando archivos de configuracion...
copy /Y acl "C:\mosquitto\config\acl" >nul
copy /Y mosquitto.conf "C:\Program Files\mosquitto\mosquitto.conf" >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo [AVISO] No se pudo copiar mosquitto.conf automaticamente.
    echo Copia manualmente: mosquitto.conf -> C:\Program Files\mosquitto\
)

echo.
echo =====================================================
echo  Usuarios creados en: %PASSWD_FILE%
echo.
echo  Credenciales:
echo  - esp32_fungifarm   : Esp32@FungiFarm2024!
echo  - app_android        : App@FungiFarm2024!
echo  - monitor_readonly   : Monitor@FungiFarm2024!
echo.
echo  SIGUIENTE PASO: Iniciar el broker con:
echo  mosquitto -c "C:\Program Files\mosquitto\mosquitto.conf" -v
echo =====================================================
pause
