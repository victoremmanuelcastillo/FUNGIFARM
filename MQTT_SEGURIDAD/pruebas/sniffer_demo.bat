@echo off
:: ================================================================
::  FUNGIFARM - Demostracion de Sniffing (Antes vs Despues TLS)
::  Muestra la diferencia entre trafico MQTT plano y cifrado
::  Requiere: npcap o Wireshark instalado para captura real
:: ================================================================

echo ================================================================
echo  FUNGIFARM - Demostracion de Cifrado TLS
echo  Comparacion: MQTT plano vs MQTTS cifrado
echo ================================================================
echo.

set BROKER=localhost
set CA=C:\mosquitto\certs\ca.crt
set MSG={"temperatura_c":22.5,"humedad_relativa_pct":85.0,"co2_ppm":1200}

echo [SIN TLS - Puerto 1883]
echo El mensaje viajaria en texto plano:
echo Payload visible: %MSG%
echo.
echo Este mensaje podria ser capturado con Wireshark:
echo   Filtro Wireshark: tcp.port == 1883
echo   Se veria: MQTT PUBLISH - topic: fungifarm/sensores
echo   Payload en texto plano: %MSG%
echo.
echo.
echo [CON TLS - Puerto 8883 MQTTS]
echo Enviando mensaje cifrado...
mosquitto_pub --cafile %CA% -h %BROKER% -p 8883 -t "fungifarm/sensores" -m "%MSG%" -u "esp32_fungifarm" -P "Esp32@FungiFarm2024!" 2>&1
echo.
echo Con Wireshark, el mismo trafico ahora muestra:
echo   Filtro Wireshark: tcp.port == 8883
echo   Se veria: TLSv1.2 Application Data (datos binarios cifrados)
echo   El payload JSON NO es visible - esta cifrado
echo.
echo ================================================================
echo  CONCLUSION: TLS protege los datos en transito
echo  Ningun atacante en la red puede leer los datos de los sensores
echo ================================================================
pause
