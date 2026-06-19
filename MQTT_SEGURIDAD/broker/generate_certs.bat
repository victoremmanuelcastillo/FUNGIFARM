@echo off
:: ================================================================
::  FUNGIFARM - Generacion de Certificados TLS para MQTTS
::  Incluye SAN (Subject Alternative Name) con IP del broker
::  Requiere: OpenSSL instalado (incluido con Git for Windows)
::  Ejecutar como Administrador
:: ================================================================

echo =====================================================
echo  FUNGIFARM - Generador de Certificados TLS
echo  Broker IP: 10.206.127.36
echo =====================================================

:: Verificar que openssl esta disponible
where openssl >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] OpenSSL no encontrado.
    echo Instala Git for Windows o descarga OpenSSL de slproweb.com
    pause
    exit /b 1
)

:: Crear directorios
if not exist "C:\mosquitto\certs"  mkdir "C:\mosquitto\certs"
if not exist "C:\mosquitto\config" mkdir "C:\mosquitto\config"
if not exist "C:\mosquitto\data"   mkdir "C:\mosquitto\data"
if not exist "C:\mosquitto\log"    mkdir "C:\mosquitto\log"

cd /d "C:\mosquitto\certs"

:: Crear archivo de extensiones SAN para el servidor
echo [req] > san.cnf
echo distinguished_name = req_distinguished_name >> san.cnf
echo x509_extensions = v3_ca >> san.cnf
echo prompt = no >> san.cnf
echo [req_distinguished_name] >> san.cnf
echo C = PE >> san.cnf
echo ST = Lima >> san.cnf
echo L = Lima >> san.cnf
echo O = FUNGIFARM >> san.cnf
echo CN = FungiFarm-CA >> san.cnf
echo [v3_ca] >> san.cnf
echo subjectKeyIdentifier = hash >> san.cnf
echo authorityKeyIdentifier = keyid:always,issuer >> san.cnf
echo basicConstraints = critical, CA:true >> san.cnf
echo keyUsage = critical, digitalSignature, cRLSign, keyCertSign >> san.cnf

echo [req_ext] > server_ext.cnf
echo subjectAltName = @alt_names >> server_ext.cnf
echo [alt_names] >> server_ext.cnf
echo IP.1 = 10.206.127.36 >> server_ext.cnf
echo DNS.1 = localhost >> server_ext.cnf

echo.
echo [1/4] Generando CA (Autoridad Certificadora)...
openssl genrsa -out ca.key 2048
openssl req -new -x509 -days 3650 -key ca.key -out ca.crt -config san.cnf
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Fallo al generar CA
    pause
    exit /b 1
)
echo [OK] CA generada: ca.key + ca.crt

echo.
echo [2/4] Generando clave y CSR del servidor broker...
openssl genrsa -out server.key 2048
openssl req -new -key server.key -out server.csr -subj "/C=PE/ST=Lima/L=Lima/O=FUNGIFARM/CN=10.206.127.36"
echo [OK] CSR del servidor generado

echo.
echo [3/4] Firmando certificado del servidor con SAN...
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial -out server.crt -days 3650 -extfile server_ext.cnf -extensions req_ext
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Fallo al firmar certificado del servidor
    pause
    exit /b 1
)
echo [OK] Certificado servidor firmado con SAN: server.crt

echo.
echo [4/4] Verificando certificado...
openssl verify -CAfile ca.crt server.crt
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Verificacion fallo
    pause
    exit /b 1
)

echo.
echo =====================================================
echo  Certificados generados en: C:\mosquitto\certs\
echo    - ca.crt      (CA publica - copiar al ESP32)
echo    - server.crt  (certificado broker)
echo    - server.key  (clave privada broker)
echo  SAN incluye: IP 10.206.127.36 + localhost
echo =====================================================
echo.
echo Huella SHA256 del CA:
openssl x509 -in ca.crt -fingerprint -sha256 -noout
echo.
echo SIGUIENTE PASO: Ejecutar setup_users.bat
pause
